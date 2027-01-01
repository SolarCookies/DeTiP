// replay checkpoint, native only: a recording's checkpoints (replay_internal.h, docs/native_replay.md, Checkpoints).
//
// A checkpoint keeps the game's own save of the garden and of the player's profile, made by the game's save serialiser
// as a save to memory makes it (serialiseManagerSnapshotGame) and the profile's save builder, each kept as the save file
// the game writes for it: the file header of its save slot (its size and offset set as the file layer sets them) and the
// save data padded to whole sectors. So a checkpoint's saves are byte for byte save files the game loads, and putting
// them back in the save root (after a crash) is all a continuation needs. They are kept in the recording's folder, apart
// from the game's own save slots, so a crash in the middle of one never touches the real saves.
//
// A garden's save file is always the serialiser's whole fixed block (about 14 MB, mostly zeroes), so each is kept
// deflated (<name>.sav.z: a magic, the file's size and the deflated file), compressed and written on the recording's writer
// (replay_writer.h) so the frame it is taken on is not held up. The recording's end waits for the writer, so every
// checkpoint is whole when the program has ended; checkpoint.json is written last, so a folder that has one has its saves.

#include <algorithm>
#include <cstring>
#include <format>

#include <nlohmann/json.hpp>

#include "core/big_endian.h"
#include "core/byte_text.h"
#include "core/profile.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/game/game_profile.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/player/player_access.h"
#include "game/replay/replay_internal.h"
#include "game/replay/replay_stream.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_garden.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"
#include "platform/platform_online.h"

namespace detip::native::replay::detail {

namespace {

using nlohmann::json;

// The file layer's sectors, and where a save file's header keeps the data's size and the bytes written (big endian
// words of appMainFileHeader_s, app_main_file_types.h).
constexpr uint32_t kSectorBytes = 0x200;
constexpr size_t kHeaderBuildOffset = 0x00;
constexpr size_t kHeaderBuildSize = 0x80;
constexpr size_t kHeaderValidationOffset = 0x80;
constexpr size_t kHeaderValidationSize = 0x30;
constexpr size_t kHeaderSizeOffset = 0xB0;
constexpr size_t kHeaderOffsetOffset = 0xB4;
constexpr size_t kHeaderNonceOffset = 0xB8;  // the nonce, the creation time and the version, to 0xCC
constexpr size_t kHeaderFieldsEnd = 0xCC;
constexpr std::string_view kGardenFile = "garden.sav.z";
constexpr std::string_view kProfileFile = "profile.sav.z";
constexpr std::string_view kInfoFile = "checkpoint.json";
constexpr char kSaveMagic[8] = {'D', 'T', 'S', 'A', 'V', 'E', 'Z', '1'};

uint32_t RoundUpToSector(size_t size) {
  return static_cast<uint32_t>((size + kSectorBytes - 1) / kSectorBytes * kSectorBytes);
}

// A save file as the file layer writes one (meAppMainFileSaveSubUnitSetMode): the slot's header with the data's size,
// rounded to sectors, as its size and offset, then the data, padded with zeroes to the sector. The header's fields are
// the slot's (its build line, validation string, nonce, creation time and version); the bytes the game leaves as they
// were in its memory (past each string's end and after the version) are zeroes here, so a checkpoint's files are the
// same on every run of a recording.
std::vector<uint8_t> SaveFile(const uint8_t* header, std::span<const uint8_t> data) {
  const uint32_t size = RoundUpToSector(data.size());
  std::vector<uint8_t> file(scene::kSavingHeaderSize + size, 0);
  const auto copyText = [&](size_t at, size_t capacity) {
    for (size_t i = at; i < at + capacity && header[i] != 0; ++i) {
      file[i] = header[i];
    }
  };
  copyText(kHeaderBuildOffset, kHeaderBuildSize);
  copyText(kHeaderValidationOffset, kHeaderValidationSize);
  std::copy(header + kHeaderNonceOffset, header + kHeaderFieldsEnd, file.begin() + kHeaderNonceOffset);
  StoreBig32(file.data() + kHeaderSizeOffset, size);
  StoreBig32(file.data() + kHeaderOffsetOffset, size);
  std::copy(data.begin(), data.end(), file.begin() + scene::kSavingHeaderSize);
  return file;
}

// Where a saving unit's file is, from the save root ("<xuid>/<title>/00000001/<content>/<file>"); empty when the unit has
// no content yet.
std::string UnitFile(const scene::scenePinataSavingUnit_s& unit) {
  if (unit.hasContent == 0 || unit.content.fileName[0] == 0) {
    return {};
  }
  const char* const name = support::supportPinataSaveGameGetSlots()[unit.index].fileName.get();
  const std::filesystem::path folder = platform::ContentFolder(platform::online::kLocalXuid, platform::kContentTypeSaveGame, unit.content.fileName);
  return (folder / (name != nullptr ? name : "")).lexically_relative(platform::SaveRoot()).generic_string();
}

bool WriteBytes(const std::filesystem::path& path, std::span<const uint8_t> bytes) {
  return platform::WriteWholeFile(path, bytes);
}

// A save file kept deflated, and read back.
bool WriteSave(const std::filesystem::path& path, std::span<const uint8_t> save) {
  ByteWriter out;
  out.Raw(kSaveMagic, sizeof(kSaveMagic));
  out.U32(static_cast<uint32_t>(save.size()));
  const std::vector<uint8_t> deflated = Deflate(save, 1);
  out.Raw(deflated.data(), deflated.size());
  return WriteBytes(path, out.Bytes());
}

bool ReadSave(const std::filesystem::path& path, std::vector<uint8_t>& save) {
  std::vector<uint8_t> file;
  if (!platform::ReadWholeFile(path, file)) {
    return false;
  }
  ByteReader in(file);
  char magic[sizeof(kSaveMagic)] = {};
  in.Raw(magic, sizeof(magic));
  const uint32_t size = in.U32();
  return !in.Failed() && std::memcmp(magic, kSaveMagic, sizeof(magic)) == 0 && Inflate(std::span<const uint8_t>(file).subspan(in.Position()), size, save);
}

// The first name of "<stem><end>", "<stem>_2<end>", "<stem>_3<end>" and so on the folder has no file of yet.
std::filesystem::path FreeName(const std::filesystem::path& folder, std::string_view stem, std::string_view end) {
  std::filesystem::path path = folder / std::format("{}{}", stem, end);
  std::error_code error;
  for (uint32_t number = 2; std::filesystem::exists(path, error); ++number) {
    path = folder / std::format("{}_{}{}", stem, number, end);
  }
  return path;
}

}  // namespace

bool CheckpointGardenPlayed() {
  // A garden of the player's own: the title's garden plays without a save content of its own.
  const scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
  if (player::playerWorkspaceGetLocalPlayer() == nullptr || saving->units[scene::kSavingUnitGarden].hasContent == 0) {
    return false;
  }
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    const app::appScene_s* scene = unit.scene;
    if (unit.id == app::kAppSceneIdGarden && unit.unload == 0 && scene != nullptr && scene->game != nullptr && scene->game->garden != nullptr) {
      return true;
    }
  }
  return false;
}

bool CheckpointCanSave() {
  // Only when the game itself would save the garden to memory now (its auto save's test). A save also keeps state that
  // only holds for the moment, such as the main draw passes a playing video turns off (appSceneWorkspace_Serialise): a
  // garden saved during the story intro loads with only the sky and the UI drawn.
  return serialise::serialiseManagerGetStage() == 0 && scene::meCanSaveGardenToMemory() != 0;
}

bool CheckpointTake(CheckpointSaves& saves) {
  DETIP_ZONE("checkpoint take");
  saves = {};
  std::vector<uint8_t> garden;
  if (!serialise::serialiseManagerSnapshotGame(garden)) {
    return false;
  }
  void* const profile = game::meGameProfileBuildSaveData();
  uint32_t profileSize = 0;
  if (profile != nullptr) {
    std::memcpy(&profileSize, profile, sizeof(profileSize));
  }
  const scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
  const scene::scenePinataSavingUnit_s& gardenUnit = saving->units[scene::kSavingUnitGarden];
  const scene::scenePinataSavingUnit_s& profileUnit = saving->units[scene::kSavingUnitProfile];
  saves.garden = SaveFile(gardenUnit.header, garden);
  saves.gardenFile = UnitFile(gardenUnit);
  if (profile != nullptr) {
    saves.profile = SaveFile(profileUnit.header, std::span<const uint8_t>(static_cast<const uint8_t*>(profile), profileSize));
    saves.profileFile = UnitFile(profileUnit);
    gl::glMemFree(profile);
  }
  return true;
}

bool CheckpointWrite(const std::filesystem::path& folder, const CheckpointSaves& saves, const replayCheckpointInfo_s& info) {
  DETIP_ZONE("checkpoint write");
  platform::CreateDirectories(folder);
  if (!WriteSave(folder / kGardenFile, saves.garden) || (!saves.profile.empty() && !WriteSave(folder / kProfileFile, saves.profile))) {
    platform::LogError("replay: the checkpoint {}'s saves could not be written to {}", info.name, folder.string());
    return false;
  }
  const json value = {
      {"name", info.name},
      {"frame", info.frame},
      {"seconds", info.seconds},
      {"playthroughSeconds", info.playthroughSeconds},
      {"reason", info.reason},
      {"gardenFile", saves.gardenFile},
      {"profileFile", saves.profileFile},
  };
  const std::string text = value.dump(2);
  if (!WriteBytes(folder / kInfoFile, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size()))) {
    platform::LogError("replay: the checkpoint {} could not be written to {}", info.name, folder.string());
    return false;
  }
  return true;
}

bool CheckpointRead(const std::filesystem::path& folder, CheckpointSaves& saves) {
  saves = {};
  std::vector<uint8_t> bytes;
  if (!platform::ReadWholeFile(folder / kInfoFile, bytes) || !ReadSave(folder / kGardenFile, saves.garden)) {
    return false;
  }
  ReadSave(folder / kProfileFile, saves.profile);
  const json value = json::parse(TextOf(bytes), nullptr, false);
  if (!value.is_object()) {
    return false;
  }
  saves.gardenFile = value.value("gardenFile", "");
  saves.profileFile = value.value("profileFile", "");
  return true;
}

std::string CheckpointGardenContent(const std::filesystem::path& folder) {
  std::vector<uint8_t> bytes;
  if (!platform::ReadWholeFile(folder / kInfoFile, bytes)) {
    return {};
  }
  const json value = json::parse(TextOf(bytes), nullptr, false);
  return value.is_object() ? std::filesystem::path(value.value("gardenFile", "")).parent_path().filename().string() : std::string();
}

bool CheckpointRestore(const std::filesystem::path& folder, const std::filesystem::path& saveRoot) {
  CheckpointSaves saves;
  if (!CheckpointRead(folder, saves) || saves.gardenFile.empty()) {
    platform::LogError("replay: the checkpoint in {} has no garden save to put back", folder.string());
    return false;
  }
  const std::filesystem::path kept = FreeName(folder, "replaced_saves", ".pack");
  if (!WriteBytes(kept, replayPackFolder(saveRoot, kPackSkip))) {
    platform::LogError("replay: the saves as they are could not be kept as {}; nothing is put back", kept.string());
    return false;
  }
  platform::LogInfo("replay: the saves as they were kept as {}", kept.string());
  const auto restore = [&](const std::string& file, const std::vector<uint8_t>& bytes) {
    if (file.empty() || bytes.empty() || file.find("..") != std::string::npos) {
      return true;
    }
    const std::filesystem::path path = saveRoot / std::filesystem::path(file);
    if (!WriteBytes(path, bytes)) {
      platform::LogError("replay: {} could not be written", path.string());
      return false;
    }
    platform::LogInfo("replay: {} put back from the checkpoint ({} bytes)", path.string(), bytes.size());
    return true;
  };
  return restore(saves.gardenFile, saves.garden) && restore(saves.profileFile, saves.profile);
}

}  // namespace detip::native::replay::detail
