#pragma once

// db, the asset database, native (stage 2): the structures of stage 1 game/db/db_types.h (and the layouts its files
// read by offset) on host data: models and their units, textures, locators, cameras, the hit test data, volumes and
// the smaller asset kinds.
//
// On the guest these sat in a CAFF's data block as the relocate callbacks left them. Natively nothing is relocated: a
// loader of assets builds each structure from the installed file (docs/native_install.md), and the comment on
// each says which file that is. Same names, fields and order as the guest's, little endian, every guest address a Ptr,
// unknown bytes kept as padding; in 32 bit pointer mode the sizes and offsets are the guest's (checked at the end).
// The scene graph of a model and its texture unit are the scenegraph module's (scenegraph_types.h).
//
// Records whose host size only the loader knows (the callout and id record chains) are walked through the record size
// accessors of db_pending.h.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/native_ptr.h"
#include "game/scenegraph/scenegraph_types.h"
#include "ml/ml_types.h"
#include "render/render_types.h"

namespace detip::native::db {

// dbAudioCueList_s: an audio cue list asset (aid_misc_pinata_audio_cuelist_*, aid_misc_common_audio_cuelist), the data
// assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records): the cues' hashes in order, the
// json's cues. On the console a 0 ended the list; natively the end is not a cue.
struct dbAudioCueList_s {
  std::vector<uint32_t> cues;
};

using ml::mlMtx44;
using ml::mlQuat;
using ml::mlRot_s;
using ml::mlVec;

// The unit types meGetUnit looks up in a model (dbModelUnit_s.type), as meGetModelUnits (821FB410) files them. The
// model converter installs the ones the glb's DETIP_scenegraph extension names in its "units" (those below with a
// record): every kind the game's models have (docs/native_progress_assets.md, Models).
enum : int32_t {
  kUnitTypeScenegraph = 0,      // scenegraph::dbScenegraph_s
  kUnitTypeLocators = 2,        // dbLocator_s
  kUnitTypeVolumeList = 4,      // dbModelVolumeList_s
  kUnitTypeExtent = 5,          // dbExtent_s
  kUnitTypeTriHits = 6,
  kUnitTypeTextures = 7,
  kUnitTypeJointMap = 8,        // dbJointMap_s
  kUnitTypeAStar = 9,
  kUnitTypeGardenSetup = 10,
  kUnitTypeAStarBreak = 14,     // dbAStarBreakConnection_s
  kUnitTypeLightVolumes = 17,   // dbLightVolumes_s
  kUnitTypeMold = 19,
  kUnitTypeVertexPath = 21,    // dbVertexPath_s
  kUnitTypeSwitches = 24,       // dbModelSwitches_s
};

// dbModelUnit_s: one unit of a model (meGetUnit, 821FB3C0): its type and its record.
struct dbModelUnit_s {
  int32_t type;
  Ptr<void> unit;
};

struct dbLocator_s;
struct dbExtent_s;
struct dbModelVolume_s;
struct dbModelVolumeList_s;
struct dbGardenSetup_s;
struct dbJointMap_s;
struct dbLightVolumes_s;
struct dbModelSwitches_s;

// dbModelRuntime_s: a model's units by type, filled by meGetModelUnits (821FB410) into the record meInitModel
// allocates. The field names give the unit type each one holds.
struct dbModelRuntime_s {
  Ptr<void> unit6;
  Ptr<void> unit11;
  uint32_t cleared;  // always 0
  Ptr<scenegraph::dbModelTextureUnit_s> textures;  // type 7
  Ptr<void> unit16;
  Ptr<void> unit19;
  Ptr<void> unit18;
  Ptr<dbExtent_s> unit5;           // the extent
  Ptr<dbJointMap_s> unit8;         // the joint map
  Ptr<void> unit3;
  Ptr<dbLightVolumes_s> unit17;    // the light volumes
  Ptr<dbLocator_s> locators;       // type 2
  Ptr<scenegraph::dbScenegraph_s> scenegraph;  // type 0
  Ptr<dbModelVolumeList_s> unit4;  // the volume list
  Ptr<dbModelSwitches_s> unit24;   // the switches
};

// dbModel_s: a model asset (meGetUnit; meInitModel, 821FB518), built by the model loader (assets/loaders/model.cpp)
// from model/<name>.glb (or accessorymodel/<name>.glb): its units in the order of the glb's DETIP_scenegraph "units",
// each its type and its record (the scene graph from the extension's own fields, the others from their unit's object),
// and model_flags. The runtime record is meInitModel's.
struct dbModel_s {
  Ptr<dbModelUnit_s> units;
  uint32_t numUnits;
  uint32_t flags;  // model_flags
  uint8_t unknown_0C[4];
  Ptr<dbModelRuntime_s> runtime;  // allocated by meInitModel
};

// dbExtent_s: a model's extent (its unit 5, the glb's "extent"), named after the beta's proximitySphere,
// boundingSphere, boundingCylinder and boundingBox.
struct dbExtent_s {
  float proximitySphereRadius;   // proximity_sphere_radius
  mlVec boundingSphereCentre;    // bounding_sphere_centre
  float boundingSphereRadius;    // bounding_sphere_radius
  mlVec boundingCylinderOffset;  // bounding_cylinder_offset
  float boundingCylinderHeight;  // bounding_cylinder_height
  float boundingCylinderRadius;  // bounding_cylinder_radius
  mlVec boundingBoxMin;          // bounding_box_min
  mlVec boundingBoxMax;          // bounding_box_max
};

// The joint references a joint map has room for. The older exports have 76; their 77th entry, which the console read
// from whatever followed the map, is kNoJointMapEntry natively.
inline constexpr uint32_t kJointMapReferences = 77;
inline constexpr uint8_t kNoJointMapEntry = 255;

// dbJointMap_s: a model's joint map (its unit 8, the glb's "joint_map"): the model's joint of each joint reference (the
// game's fixed list of named joints: the head, the mouth, the feet...), kNoJointMapEntry for none.
struct dbJointMap_s {
  uint8_t joints[kJointMapReferences];
};

// The most switches a model has (two bits of the instance's switch bytes each).
inline constexpr uint32_t kModelMaxSwitches = 64;

// dbModelSwitches_s: the switches a model has (its unit 24, the glb's "switches"): how many and a bit per switch
// (present), set when the model has it.
struct dbModelSwitches_s {
  uint8_t numSwitches;  // count
  uint8_t unknown_01;   // unknown_01: 4 in every model, read by nothing
  uint8_t present[kModelMaxSwitches / 8];
};

// dbTexture_s: a texture as the game binds and draws it (dbTextureGetCurrentFrameHeader, 821FC728): an open texture
// asset, the data assetManOpen gives for one, or a texture the game made around a render target or a photo
// (dbTextureCreateDbTextureFromExistingD3DTexture). Other structures hold it by value at the guest's offsets (the party
// map's photo slots, the tag editor's, a pinata label's), so it keeps the guest's 28 bytes in 32 bit pointer mode.
//
// A texture asset is installed as texture/<name>.dds (a model's own ones model/<model>/<slot name>.dds) and a row of
// content/textures.csv; the texture loader (assets/loaders/texture.cpp) fills this record from that row by
// column name, its column given at each field. On the console 52 byte D3D frame headers followed the record (at its
// second word's offset), made over the texels by dbTextureInitTexture, sizeOfOneFrame bytes apart. Natively the frames
// are the renderer's texture of the DDS (renderTexture), each frame a slice of it: a draw binds the texture and the
// frame (render::TextureRef), and nothing reads a frame header.
struct dbTexture_s {
  uint32_t format;                  // format_index: the game's texture format table entry (dbTextureFormatLookup)
  render::TextureId renderTexture;  // the renderer's texture of the DDS, found by the asset's aid (or name); none for
                                    // a texture not installed or before the renderer runs
  uint16_t width;                   // width
  uint16_t height;                  // height
  uint8_t type;                     // type: kTextureType2D, kTextureTypeCube or kTextureTypeArray ("2d", "cube", "array")
  uint8_t flags;                    // flags: kTextureFlagEmbedded; the tools' other bits are read by nothing
  uint8_t userDefined;              // 1 for a texture shared through the asset manager (a model's texture unit sets it)
  uint8_t maxLOD;                   // levels: the mip level count
  uint8_t framesPerSecond;          // fps: the frame rate of a flipbook, 0 for none
  uint8_t numFrames;                // frames: the frame count (the array texture's slices, one after its init)
  uint8_t currentFrameLoaded;       // the frame to bind, set when the texture is bound
  uint8_t requiredFrame;            // the frame asked for, kNoFrameRequired when none
  Ptr<void> imageDataStart;         // physical texels the game allocated itself, freed with the texture; never set for
                                    // an asset, whose texels are the renderer's
  uint32_t sizeOfOneFrame;          // guest_frame_bytes: the console's bytes of one frame of texels, which the asset
                                    // system counts as the asset's GPU size
};

inline constexpr uint8_t kNoFrameRequired = 255;
inline constexpr uint8_t kTextureFlagEmbedded = 0x40;  // the texture lives inside another allocation

// dbTexture_s.type: a 2D texture per frame, a cube per frame, or one array texture holding every frame as a slice.
inline constexpr uint8_t kTextureType2D = 0;
inline constexpr uint8_t kTextureTypeCube = 1;
inline constexpr uint8_t kTextureTypeArray = 2;

// dbLocatorUnit_s: one locator: an id, the joint it hangs off (-1 for none) and a 3 by 4 matrix whose last column is
// the position (dbLocatorGetNextUnitWithId, 821FAFD8).
struct dbLocatorUnit_s {
  uint16_t id;
  int16_t joint;
  float mtx[3][4];
};

// dbLocator_s: the locators of a model (its unit 2, the glb's "locators": each its id, joint and matrix).
struct dbLocator_s {
  uint32_t numLocators;
  Ptr<dbLocatorUnit_s> units;
};

// A model's locators, numLocators of them.
inline const dbLocatorUnit_s* LocatorUnits(const dbLocator_s* locators) {
  return locators->units;
}

// dbMemTableUnit_s: one range of lookups of a memory table (dbMemTableGetPhysicalAddressFromLookup, 821FB240).
struct dbMemTableUnit_s {
  Ptr<uint8_t> address;
  uint32_t numEntries;
};

// dbMemTable_s: the header; the units follow.
struct dbMemTable_s {
  uint8_t unknown_00[4];
  uint32_t numEntries;  // units
};

// dbFloatStream_s: numKeys float keys spread evenly over duration (dbFloatStreamGetLinearlyInterpolatedPositionAtTime,
// 821FAC60).
struct dbFloatStream_s {
  uint16_t numKeys;
  uint8_t unknown_02[2];
  float duration;
  Ptr<float> keys;
};

// dbCamera_s: an animated camera (dbCameraRelocate, 821FA6B8; dbCameraGetPositionAtTime, 821FA740), built from a
// camera of a cutscene's json (cutscene/<name>.json, its "cameras"). The last two streams' names are proposed: the
// cutscene player reads them as the lens (focal length) and the aspect ratio (cutsceneInstAdjustVirtualCam, 821F6F10).
struct dbCamera_s {
  dbFloatStream_s position[3];  // x, y, z
  dbFloatStream_s rotation[4];  // a quaternion's x, y, z, w
  dbFloatStream_s lens;
  dbFloatStream_s aspect;  // no keys for a camera that keeps the display's aspect
};

// dbAStarNode_s: one node of a model's path finding grid (16 bytes, the position first). The flags word: bit 0 confined,
// bit 1 clear for one more not player see through count, bit 2 force visibility, bit 3 camera solid, bits 13 to 15 how
// it stands on the floor, the top byte's low five bits its surface (meInitialiseDataFromBackgroundModelData).
struct dbAStarNode_s {
  mlVec position;
  uint16_t unknown_0C;  // never read
  uint16_t flags;
};

// dbAStar_s: the path finding grid of a model, its unit 9 (name proposed; offsets from dbAStarGetMinMax, 821FA110): its
// sides in nodes, the cell size and the nodes. Only the garden backgrounds have one; the model's glb gives it ("astar"
// of the unit, docs/native_install.md).
struct dbAStar_s {
  int32_t width;
  int32_t height;
  int32_t cell;  // the cell size, whole units
  Ptr<dbAStarNode_s> nodes;
};

// dbAStarNodePair_s: two nodes of the A* grid, by their index in it (x + z * the grid's width).
struct dbAStarNodePair_s {
  int32_t a;
  int32_t b;
};

// dbAStarBreakConnection_s: a model's unit 14 (name proposed; read by meBreakConnections, 8225BB80): the pairs of A*
// nodes whose connection the model breaks, where the grid joins two cells its walls keep apart. On the console the count
// is the halfword at +2 and the pairs follow the pointer at +4; the model's glb gives them ("astar_break" of the unit).
// No retail model has one, so meGetUnit finds none and the grid keeps its connections; a mod's background may add one.
struct dbAStarBreakConnection_s {
  int32_t count;
  Ptr<const dbAStarNodePair_s> pairs;
};

// The cutscene records: a cutscene asset (aid_cutscene_*) as the cutscene loader (assets/loaders/cutscene.cpp)
// gives it from content/cutscene/<name>.json and the glb of each object's animation beside it (docs/native_install.md
// 10.4, Cutscene). The beta PDB's names are not known for these; the names are proposed after the cutscene player's
// readers (game/cutscene/cutscene_inst.cpp) and are the json's field names. On the console the asset was a 16 byte head
// (numFrames, numCameras, numAnimations, duration and the two arrays' pointers), the arrays, the names and the camera
// keys in one block, each object's animation an asset of its own after the caff's pool.
inline constexpr uint32_t kCutsceneNameSize = 128;

// dbCutsceneAnimation_s: one object of a cutscene and its animation (20 bytes on the console): "animations" of the json.
struct dbCutsceneAnimation_s {
  char name[kCutsceneNameSize];  // its model's aid ("aid_model_..."), whose stats make the object; a "background" not
                                 // "props" object is the scene's background
  Ptr<void> asset;               // its animation, an anim::animBase as asset type 2 initialises it
  float modelScale;              // its model's scale, 1 outside 0 to 1000
  uint8_t tag;                   // what the cutscene's events name it by
  uint8_t flags;                 // bit 0: it casts a shadow
};

// dbCutsceneCamera_s: one camera of a cutscene (0x70 bytes on the console): "cameras" of the json.
struct dbCutsceneCamera_s {
  char name[kCutsceneNameSize];  // the camera's shape in the tools ("cameraShape1")
  dbCamera_s camera;
};

// dbCutscene_s: a cutscene asset (dbCutsceneRelocataCallback, 821FAAE0): its length, its cameras (the last one is the
// one it plays) and its objects.
struct dbCutscene_s {
  uint16_t numFrames;  // the frames it was made with (no reader reads it)
  uint8_t numCameras;
  uint8_t numAnimations;
  float duration;  // seconds
  Ptr<dbCutsceneCamera_s> cameras;        // [numCameras]
  Ptr<dbCutsceneAnimation_s> animations;  // [numAnimations]
};

// The callout records: what an avatar does when its code calls a callout out by id (avatarCalloutExec). A callout asset
// (aid_callout_*) is given by the callout loader (assets/loaders/callout.cpp) from callout/<name>.json as its
// records in one block, the Null record last: the asset's data is its first record, the next record is the next
// dbCallout_s, and the Null record's calloutLink leads on to the linked asset's records (docs/native_install.md 10.4,
// Callout). Names are the beta PDB's; retail keeps its aids as 8 bytes and has no sizeOf in the head.

inline constexpr uint32_t kCalloutIdSize = 64;    // avCalloutId
inline constexpr uint32_t kCalloutCueSize = 128;  // audioCueId_s

// dbCallout_e: a record's type (calloutDb), the json's "calloutDb" by kCalloutTypeNames.
enum dbCallout_e : uint16_t {
  kCalloutNull = 0,
  kCalloutSfxParticle = 1,
  kCalloutSfxOnly = 2,
  kCalloutParticleOnly = 3,
  kCalloutAttachedEmitter = 4,
  kCalloutAttachedEmitterLocator = 5,
  kCalloutAttachedEmitterVolumes = 6,
  kCalloutRumble = 7,
  kCalloutFxCustom = 8,
  kCalloutCamShake = 9,
  kCalloutOneShotTune = 10,
  kCalloutTypeCount = 11,
};
inline constexpr const char* kCalloutTypeNames[] = {"Null", "SfxParticle", "SfxOnly", "ParticleOnly", "AttachedEmitter", "AttachedEmitterLocator", "AttachedEmitterVolumes", "Rumble", "FxCustom", "CamShake", "OneShotTune"};

// dbCallout_CommonAndSize_s: the head every record starts with. The readers hold a record by its head.
struct dbCallout_CommonAndSize_s {
  uint16_t chainToParent;  // nonzero: a run of this id goes on into the linked asset's records
  uint16_t calloutDb;      // dbCallout_e
  char avCalloutId[kCalloutIdSize];  // the callout's id name (avatarCalloutId_...)
};

// Each type's extra (dbCalloutExtra_<Type>_s). The aids are the 8 bytes every native module keeps one in.
struct dbCalloutExtra_Null_s {
  uint8_t aidCalloutLink[8];  // the callout asset the records go on into, zero for none
};
struct dbCalloutExtra_SfxParticle_s {
  char audioCue[kCalloutCueSize];  // the sound's cue name, empty for none
  int32_t avSfxChannel;
  uint8_t aidOpCodeParticle[8];    // the effect, zero for none
};
struct dbCalloutExtra_SfxOnly_s {
  int32_t channel;
  char audioCue[kCalloutCueSize - 4];  // retail's record is 200 bytes: the cue takes what is left of it
};
struct dbCalloutExtra_ParticleOnly_s {
  uint8_t aidOpCodeParticle[8];
};
struct dbCalloutExtra_AttachedEmitter_s {
  uint8_t emitterAid[8];
  int32_t attachToJoint;  // nonzero: on joint jointRef, else on the avatar
  int32_t jointRef;
  uint32_t flags;
  float scale;            // retail's own (the beta has none): the emitter's scale
};
struct dbCalloutExtra_AttachedEmitterLocator_s {
  uint8_t emitterAid[8];
  int32_t locatorId;
  uint32_t flags;
};
struct dbCalloutExtra_AttachedEmitterVolumes_s {
  uint8_t emitterAid[8];
  int32_t useAllVolumes;  // nonzero: every volume, else those of volMask
  uint32_t volMask;
  uint32_t flags;
};
struct dbCalloutExtra_Rumble_s {
  uint8_t rumbleAid[8];
  int32_t privateFlag;
};
struct dbCalloutExtra_FxCustom_s {
  uint8_t fxcustomAid[8];
};
struct dbCalloutExtra_CamShake_s {
  uint8_t camShakeAid[8];
};
struct dbCalloutExtra_OneShotTune_s {
  char audioCue[kCalloutCueSize];
};

// dbCallout_s: one record: the head, then the extra of its type (the member named after it).
struct dbCallout_s {
  dbCallout_CommonAndSize_s common;
  union {
    dbCalloutExtra_Null_s null;
    dbCalloutExtra_SfxParticle_s sfxParticle;
    dbCalloutExtra_SfxOnly_s sfxOnly;
    dbCalloutExtra_ParticleOnly_s particleOnly;
    dbCalloutExtra_AttachedEmitter_s attachedEmitter;
    dbCalloutExtra_AttachedEmitterLocator_s attachedEmitterLocator;
    dbCalloutExtra_AttachedEmitterVolumes_s attachedEmitterVolumes;
    dbCalloutExtra_Rumble_s rumble;
    dbCalloutExtra_FxCustom_s fxCustom;
    dbCalloutExtra_CamShake_s camShake;
    dbCalloutExtra_OneShotTune_s oneShotTune;
  } extra;
  // The Null record's calloutLink: the linked asset's first record, opened by dbCalloutAsset_meInitAsset; null
  // otherwise and before.
  Ptr<const dbCallout_s> calloutLink;
};

// A record from its head, and the record after it in its block (a Null record has none after it).
inline const dbCallout_s* dbCalloutRecord(const dbCallout_CommonAndSize_s* head) {
  return reinterpret_cast<const dbCallout_s*>(head);
}
inline dbCallout_s* dbCalloutRecord(dbCallout_CommonAndSize_s* head) {
  return reinterpret_cast<dbCallout_s*>(head);
}
inline const dbCallout_CommonAndSize_s* dbCalloutNextInBlock(const dbCallout_CommonAndSize_s* head) {
  return &(dbCalloutRecord(head) + 1)->common;
}

// dbIdCommon_s: the head of a typed record of an id chain (dbIdGetNextOfType, 821FAF80).
struct dbIdCommon_s {
  int32_t type;  // dbID, 0 (dbID_Null) at the end of a chain
};

// dbFontHeader_s: a bitmap font's head (the beta PDB's names): the characters it covers, its frames, its texture's
// height and its glyphs' height in texels, its glyph count, and the shape of its bit packed initial lookup table.
struct dbFontHeader_s {
  int32_t minUnicodeVal = 0;
  int32_t maxUnicodeVal = 0;
  int32_t numberOfFrames = 0;
  float textureHeight = 0.0f;
  float glyphHeights = 0.0f;
  int32_t totalGlyphs = 0;
  int32_t totalGlyphsRange = 0;               // the characters the initial lookup table has an entry for
  int32_t bitsPerInitalLookUpTableEntry = 0;  // the PDB's spelling
  int32_t bitsForInitalLookUpTable = 0;
  int32_t bytesForInitalLookUpTable = 0;
};

// dbFontLookup_s: a glyph's place in the font's texture, in texture coordinates.
struct dbFontLookup_s {
  float minU = 0.0f;
  float minV = 0.0f;
  float maxU = 0.0f;
  float maxV = 0.0f;
};

// dbFont_s: an open bitmap font (aid_font_<name>, installed as content/font/<name>.json and its texture as
// content/font/<texture>.dds), the data assetManOpen gives for it. On the console the initial lookup table was bit
// packed (an entry of bitsPerInitalLookUpTableEntry bits a character, the low bits first) and the texture a pointer to
// the caff's texture asset; natively the table is a glyph a character from header.minUnicodeVal (0 for none) and the
// texture is named. Only the localisation tools' two Arial fonts are of this type, and no code of the retail game reads
// them; the font loader (assets/loaders/font.cpp) fills it.
struct dbFont_s {
  dbFontHeader_s header;
  std::vector<uint32_t> initialLookupTable;
  std::vector<dbFontLookup_s> lookupTable;
  std::string texture;  // the texture asset's name ("aid_texture_<the font's rest>")
};

// dbUIMenuItem_e: the kinds of a UI menu item (the beta PDB's unnamed enum of dbUIMenuItem_* values). The retail game
// added two the beta does not have, which take the names of what the shops do with them.
enum dbUIMenuItem_e : int32_t {
  dbUIMenuItem_Null = 0,                  // ended the console's script
  dbUIMenuItem_PinataStarMenu = 1,
  dbUIMenuItem_PinataShopItem = 2,        // a tag the shop sells (tagDb)
  dbUIMenuItem_PinataShopIgnoreItem = 3,  // a tag kept out of the shop's classes (tagDb)
  dbUIMenuItem_PinataShopClass = 4,       // every unlocked tag of a class (tagClass)
  dbUIMenuItem_PinataMessages = 5,
  dbUIMenuItem_PinataInvites = 6,
  dbUIMenuItem_PinataGuests = 7,
  dbUIMenuItem_PinataTinkerTicket = 8,    // type
  dbUIMenuItem_PinataHunterService = 9,   // type
  dbUIMenuItem_PinataHunterCollect = 10,
  dbUIMenuItem_PinataAvatarInfoTab = 11,  // type, texture, loctextEntry
  dbUIMenuItem_PinataShopObstacle = 12,   // retail only: an obstacle removal (obstacle)
  dbUIMenuItem_PinataShopTagGroup = 13,   // retail only: the tags of a tag group asset (tagGroup)
};

// dbUIMenuItem_s: one item of a UI menu items asset, its kind (dbUIMenuItem_Common_Structure_s::itemEnum) and the
// members its kind's dbUIMenuItem_<kind>_Structure_s has, by the beta PDB's names (the retail data keeps tags as
// numbers and textures as aids where the beta kept their names). A member its kind does not have stays zero or empty.
struct dbUIMenuItem_s {
  int32_t itemEnum = dbUIMenuItem_Null;
  int32_t tagDb = 0;            // PinataShopItem, PinataShopIgnoreItem: the tag
  int32_t tagClass = 0;         // PinataShopClass: the tag class (supportPinataTagClass_e)
  int32_t type = 0;             // PinataTinkerTicket, PinataHunterService: which one; PinataAvatarInfoTab: the tab's id
  uint8_t texture[8] = {};      // PinataAvatarInfoTab: the tab's icon, the eight bytes every native module keeps an aid in
  std::string loctextEntry;     // PinataAvatarInfoTab: the tab's text key, "avatarinfo" mangled with it
  int32_t obstacle = 0;         // PinataShopObstacle: the obstacle removal
  uint8_t tagGroup[8] = {};     // PinataShopTagGroup: the tag group asset's aid
};

// dbUIMenuItems_s: an open UI menu items asset (aid_uimenuitems_<name>, installed as content/uimenuitems/<name>.json),
// the data assetManOpen gives for it: its items in order. On the console it was a script of op codes (each its size,
// rounded up to 8 to the next, and its kind) ended by a Null one; the uimenuitems loader
// (assets/loaders/uimenuitems.cpp) fills this, and the shops' lists and the avatar info tabs read it.
struct dbUIMenuItems_s {
  std::vector<dbUIMenuItem_s> items;
};

// dbGardenSetup_s: the garden setup, unit 10 of a garden's background model (docs/re/terrain_draw.md 2.2,
// docs/native_install.md 2.3), from its glb: what the ground's fields start as, a record per vertex (x * rowStride + z),
// and the meshes drawn with the ground, around its diggable square: the perimeter (the land about the plot), the long
// grass patches on it and the water. Native form: the vertices are floats as the shaders read them (the console had
// packed 40, 24 and 12 byte ones), every index 32 bit, and the GPU buffer headers a mesh had in place are gone, as the
// renderer makes its buffers from these (game/diggablesurface/diggablesurface_render.cpp).
struct dbGardenSetupVertex_s {
  float height;
  float undried;  // 1 - the dried ground
  float longGrass;
  float grass;
  float snow;
  float sand;
};

struct dbGardenPerimeterVertex_s {
  float position[3];
  float normal[3];
  float binormal[3];
  float tangent[3];
  float texCoord0;
  float texCoord1;
  float texCoord2[2];
  float colour[4];
};

struct dbGardenLongGrassVertex_s {
  float position[3];
  float normal[3];
  float texCoord0[4];
  float texCoord1[2];
};

struct dbGardenWaterVertex_s {
  float position[3];
};

// A mesh with its box. A long grass mesh's indices are quads over four copies of its vertices (corner * numVertices +
// vertex), the others' triangles.
struct dbGardenMesh_s {
  ml::mlVec min;
  ml::mlVec max;
  Ptr<const void> vertices;  // of the list's vertex struct
  int32_t numVertices;
  Ptr<const uint32_t> indices;
  int32_t numIndices;
  Ptr<const char> setName;  // a perimeter mesh's texture set, null for none
};

struct dbGardenSetup_s {
  int32_t rowStride;  // vertices along a side (129)
  Ptr<dbGardenSetupVertex_s> vertices;
  Ptr<dbGardenMesh_s> perimeterMeshes;
  int32_t perimeterCount;
  Ptr<dbGardenMesh_s> patchMeshes;
  int32_t patchCount;
  Ptr<dbGardenMesh_s> waterMeshes;
  int32_t waterCount;
};

// A mould's vertex: x, y, z and a value carried to the surface.
struct dbMoldVertex_s {
  float x, y, z;
  float value;
};

// A mould's triangle: its three vertex indices and the hit layer it belongs to.
struct dbMoldTriangle_s {
  uint32_t index[3];
  uint32_t type;
};

// dbMoldGeometry_s: a mould's geometry (dbMoldGeometryDoXZHitTest, 821FB958), the shape a house block, a fence or a
// path presses into the garden's surface, from its model's glb: its vertices, its triangles and the two corners of
// its bounds (+16 and +28, which the diggable surface reads).
struct dbMoldGeometry_s {
  Ptr<dbMoldVertex_s> vertices;
  uint32_t vertexCount;  // the game never reads it
  Ptr<dbMoldTriangle_s> triangles;
  uint32_t count;  // triangles
  mlVec boundA;
  mlVec boundB;
};

// dbModelVolume_s: a volume unit of a model (its unit 5 is the first, the volume list's follow each other): its type
// (3 for one with a material at +0x20), an id, the surfaces it is, the joint it moves with (-1 for none), a surface
// and a byte, and the radius. avatar::avatarVolumeUnit_s is the same record.
struct dbModelVolume_s {
  uint8_t type;
  uint8_t size;      // the bytes to the next record, 0 for the last (natively the volume list's record size)
  int16_t switchId;  // the model switch the volume belongs to, -1 for any
  uint32_t surfaceMask;
  int16_t joint;
  uint16_t surfaceFlags;
  uint8_t surfaceType;
  uint8_t unknown_0D[3];
  float radius;
};

// A sphere volume: its centre, and a material for type 3.
struct dbVolumeSphere_s {
  dbModelVolume_s unit;
  mlVec centre;
  uint32_t material;  // type 3 only
};

// A cylinder volume: the height, the base and the axis.
struct dbVolumeCylinder_s {
  dbModelVolume_s unit;
  float height;
  mlVec base;
  mlVec axis;
};

inline constexpr uint8_t kVolumeTypeSphere = 0;
inline constexpr uint8_t kVolumeTypeCylinder = 1;
inline constexpr uint8_t kVolumeTypeWithMaterial = 3;

// The bytes of the largest volume record (a cylinder), each record's room in a volume list.
inline constexpr uint32_t kModelVolumeRecordBytes = 48;

// A volume record of a volume list: room for any type, its fields read through its type's view (dbModelVolume_s,
// dbVolumeSphere_s, dbVolumeCylinder_s).
union dbModelVolumeRecord_s {
  dbModelVolume_s unit;
  dbVolumeSphere_s sphere;
  dbVolumeCylinder_s cylinder;
};

// dbModelVolumeList_s: a model's volume list (its unit 4, the glb's "volumes"): the count, the radius the model is
// culled at, and the volumes in order (each its type, switch, surface mask, joint, surface and radius, then a
// sphere's centre and material or a cylinder's height, base and axis). On the console the records followed each other
// by their own size, the last of size 0; natively they are an array (dbModelVolumeListGetFirst, ...GetNext), each
// record's size its room in the array (0 for the last), for the readers that still step by it.
struct dbModelVolumeList_s {
  int32_t count;     // the volumes' count
  float cullRadius;  // cull_radius
  Ptr<dbModelVolumeRecord_s> volumes;
};

// dbLightVolume_s: a light of a model (glModelPointLight_s on the game side, which copies it into a scene light): its
// type, place, size, colour, joint, direction, cone, textures by index into the unit's texture unit and its flicker.
struct dbLightVolume_s {
  int32_t type;
  mlVec position;
  float radius;
  float colour[4];
  int32_t joint;  // -1 for none
  mlVec direction;
  mlVec up;
  float fov;
  float attenuationDistance;
  uint32_t isMain;
  int32_t colourTexture;  // an index into the unit's texture unit
  int32_t noiseTexture;
  Ptr<float> keyframedIntensity;
  uint32_t numKeyframes;
  float animationDurationSecs;
  float animationTimestepSecs;
};

// dbLightVolumes_s: a model's light volumes (its unit 17, the glb's "lights": "lights" and "textures"): the lights and
// the texture unit they name textures of (meInitModel opens and initialises its textures).
struct dbLightVolumes_s {
  Ptr<dbLightVolume_s> lights;
  int32_t numLights;
  scenegraph::dbModelTextureUnit_s textures;
};

// dbTriHitPrim_s: one primitive of a tri hit's primitive array (20 bytes): the indices of its three corners in the
// vertex array, its surface mask, its group (0 for none) and a surface type byte.
struct dbTriHitPrim_s {
  uint32_t corner[3];
  uint32_t surfaceMask;
  uint8_t group;
  uint8_t surfaceType;
  uint8_t unknown_12[2];
};

// dbTriHitPrimArray_s: a count of primitives and where they are.
struct dbTriHitPrimArray_s {
  uint32_t count;
  Ptr<dbTriHitPrim_s> prims;
};

// dbTriHitUnit_s: the head of a tri hit unit: its type (its row of the hit function table; below 3 a triangle unit), the
// surfaces it is, its size (the host bytes to the next unit) and its id.
struct dbTriHitUnit_s {
  uint8_t type;
  uint8_t unknown_01[3];
  uint32_t surfaceMask;  // SurfaceMask_e
  uint32_t size;
  uint32_t id;           // 4661 for a triangle hit unit
};

enum : uint8_t {
  kTriHitTypeBanjoCubes = 1,
  kTriHitTypeJoint = 2,
};

// dbTriHit_s: a model's triangle hit units (dbTriHitTestMovingPoint, 821FEF48), from its glb: a count and the position
// array (mlVec, 12 bytes each) the primitives index; the units follow the header.
struct dbTriHitPosArray_s {
  uint8_t type;
  uint8_t fp;
  uint8_t stride;
  uint8_t unused_03;
  uint32_t numPositions;
  Ptr<mlVec> positions;
};

struct dbTriHit_s {
  int32_t numUnits;
  dbTriHitPosArray_s posArray;
};

// dbTriHitBanjoCubes_s: a tri hit made of cubes, a grid of primitive arrays: cell (x, y, z) is array x + y * rowStride +
// z * layerStride.
struct dbTriHitBanjoCubes_s {
  dbTriHitUnit_s unit;
  int32_t lowCell[3];
  int32_t highCell[3];
  int32_t rowStride;
  int32_t layerStride;
  uint32_t numArrays;
  int32_t cellSize;
  int32_t origin[3];
  dbTriHitPrimArray_s arrays[1];  // numArrays of them
};

// dbTriHitJoint_s: a tri hit part that moves with a joint.
struct dbTriHitJoint_s {
  dbTriHitUnit_s unit;
  dbTriHitPrimArray_s prims;
  uint32_t joint;
};

// The vertex path: the node graph of a model that characters walk, climb and fly along (a plant's branches, a home's
// way in and out, a garden background's paths). It is a model's unit 21, in a model asset or in the model's extras
// asset (type modelextras, a model with no scene graph whose only unit is the vertex path, for the garden
// backgrounds); glModelGetDbVertexPath takes the extras' first. The model loader (assets/loaders/model.cpp)
// fills it from the glb's DETIP_scenegraph unit "vertex_path" (docs/native_install.md 10.4, Vertex path). Names and
// layout are the beta PDB's; in 32 bit pointer mode the sizes are the guest's (checked at the end).

// dbVertexPath_s.versionId of every vertex path the game reads (glModelGetDbVertexPath ignores another).
inline constexpr float kVertexPathVersion = 1.01f;

// dbVertexPathNodeType_e: what a node is on its path (the glb's node "type").
enum dbVertexPathNodeType_e : uint32_t {
  kVertexPathNodeNull = 0,
  kVertexPathNodeTierEntryPoint = 1,
  kVertexPathNodeIntermediatePoint = 2,
  kVertexPathNodeTierExitPoint = 3,
  kVertexPathNodeEventPoint = 4,
  kVertexPathNodeTypeCount = 5,
};

// dbVertexPathType_e: the kind of path a node or path belongs to (the glb's "path_type").
enum dbVertexPathType_e : uint32_t {
  kVertexPathTypeNone = 0,
  kVertexPathTypeClimbPath = 1,
  kVertexPathTypeWalkIntoHome = 2,
  kVertexPathTypeWalkPath = 3,
  kVertexPathTypeFlyIntoHome = 4,
  kVertexPathTypeFlyToPerch = 5,
  kVertexPathTypeWalkToEggWaiting = 6,
  kVertexPathTypeWalkToEgg = 7,
  kVertexPathTypeFlyToPerimeter = 8,
  kVertexPathTypePerchToPerimeter = 9,
  kVertexPathTypePerchToPerch = 10,
  kVertexPathTypeStorkHome = 11,
  kVertexPathTypeWalkOutOfHome = 12,
  kVertexPathTypeFlyOutOfHome = 13,
  kVertexPathTypeCount = 14,
};

// dbVertexPathSize_e: the largest pinata a path takes (the glb's "size" and "path_size").
enum dbVertexPathSize_e : uint32_t {
  kVertexPathSizeSmall = 0,
  kVertexPathSizeMedium = 1,
  kVertexPathSizeLarge = 2,
  kVertexPathSizeCount = 3,
};

// The names the glb gives the enums above, in their order (the PDB's names without their prefix).
inline constexpr const char* kVertexPathNodeTypeNames[] = {"Null", "TierEntryPoint", "IntermediatePoint", "TierExitPoint", "EventPoint"};
inline constexpr const char* kVertexPathTypeNames[] = {"None", "ClimbPath", "WalkIntoHome", "WalkPath", "FlyIntoHome", "FlyToPerch", "WalkToEggWaiting", "WalkToEgg", "FlyToPerimeter", "PerchToPerimeter", "PerchToPerch", "StorkHome", "WalkOutOfHome", "FlyOutOfHome"};
inline constexpr const char* kVertexPathSizeNames[] = {"Small", "Medium", "Large"};

// dbVertexPathDestType_e: the two ends of a path a node's distanceToDest counts towards.
enum : uint32_t {
  kVertexPathDestEntry = 0,
  kVertexPathDestExit = 1,
  kVertexPathDestCount = 2,
};

// dbVertexPathNode_s: one node of a vertex path (the glb's "nodes", in order; dbVertexPathNode_Serialise, 821FF258).
// The links are pointers into the path's own node list, which the loader rebuilds from the glb's node indices.
struct dbVertexPathNode_s {
  uint32_t type;      // dbVertexPathNodeType_e
  uint32_t pathType;  // dbVertexPathType_e
  uint32_t size;      // dbVertexPathSize_e, not serialised
  uint16_t tier;
  uint16_t pathId;    // the index of its path in vertexPathList (and of the avatar's runtime branch)
  uint16_t eventId;   // what an event point does, by its path type (dbVertexPathEvent_<type>_e)
  mlVec pos;
  mlVec normal;
  uint16_t distanceToDest[kVertexPathDestCount];      // the steps to the path's entry and to its exit
  Ptr<Ptr<dbVertexPathNode_s>> connectedNodePtrList;  // the nodes it links to ("connected"), not serialised
  int32_t connectedNodePtrListSize;
  Ptr<dbVertexPathNode_s> tierTransitionNodePtr;      // the node it leads on to on another tier ("tier_transition"), or null
};

// dbVertexPathInfo_s: one path of a vertex path (the glb's "paths", in order).
struct dbVertexPathInfo_s {
  int32_t mayaPathId;
  uint32_t pathType;  // dbVertexPathType_e
  uint32_t pathSize;  // dbVertexPathSize_e
  uint16_t numPerchPoints;
  uint16_t tier;
  uint16_t numEntryPoints;
  uint16_t numExitPoints;
};

// dbVertexPath_s: a model's vertex path (its unit 21): the nodes, the paths, and the indices of the nodes that are the
// paths' entry points, exit points and event points.
struct dbVertexPath_s {
  float versionId;  // kVertexPathVersion
  Ptr<dbVertexPathNode_s> vertexNodeList;
  int32_t vertexNodeListSize;
  Ptr<dbVertexPathInfo_s> vertexPathList;
  int32_t vertexPathListSize;
  Ptr<int32_t> entryPointNodeIdxList;
  int32_t entryPointNodeIdxListSize;
  Ptr<int32_t> exitPointNodeIdxList;
  int32_t exitPointNodeIdxListSize;
  Ptr<int32_t> eventPointNodeIdxList;
  int32_t eventPointNodeIdxListSize;
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets (stage 1 game/db and the offsets its files read).
static_assert(sizeof(dbModelUnit_s) == 0x8 && sizeof(dbModel_s) == 0x14 && sizeof(dbModelRuntime_s) == 0x3C);
static_assert(sizeof(dbTexture_s) == 0x1C && sizeof(dbLocatorUnit_s) == 0x34 && sizeof(dbExtent_s) == 0x40 && sizeof(dbLightVolume_s) == 100);
static_assert(sizeof(dbMemTableUnit_s) == 0x8 && sizeof(dbMemTable_s) == 0x8 && sizeof(dbFloatStream_s) == 0xC && sizeof(dbCamera_s) == 0x6C);
static_assert(sizeof(dbAStarNode_s) == 16 && sizeof(dbAStar_s) == 16 && offsetof(dbCutscene_s, animations) == 12);
static_assert(sizeof(dbMoldVertex_s) == 16 && sizeof(dbMoldTriangle_s) == 16 && offsetof(dbMoldGeometry_s, boundB) == 28);
static_assert(sizeof(dbModelVolume_s) == 0x14 && offsetof(dbVolumeSphere_s, material) == 0x20 && offsetof(dbVolumeCylinder_s, axis) == 0x24 && sizeof(dbModelVolumeRecord_s) == kModelVolumeRecordBytes);
static_assert(sizeof(dbTriHitPrim_s) == 20 && sizeof(dbTriHitPrimArray_s) == 8 && sizeof(dbTriHitUnit_s) == 16 && sizeof(dbTriHit_s) == 16);
static_assert(offsetof(dbTriHitBanjoCubes_s, numArrays) == 48 && offsetof(dbTriHitBanjoCubes_s, arrays) == 68 && offsetof(dbTriHitJoint_s, joint) == 24);
static_assert(sizeof(dbVertexPathNode_s) == 60 && offsetof(dbVertexPathNode_s, pos) == 20);
static_assert(offsetof(dbVertexPathNode_s, distanceToDest) == 44 && offsetof(dbVertexPathNode_s, tierTransitionNodePtr) == 56);
static_assert(sizeof(dbVertexPathInfo_s) == 20 && sizeof(dbVertexPath_s) == 44 && offsetof(dbVertexPath_s, exitPointNodeIdxList) == 28);
#endif

}  // namespace detip::native::db
