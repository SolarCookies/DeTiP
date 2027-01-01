// The XEX2 reader (xex.h): its headers, its image decrypted and rebuilt, and a resource out of the image.
//
// XEX2: {"XEX2", module flags, the image's file offset, reserved, the security info's offset, the optional header
// count}, then the optional headers ({key, value or offset}). The security info holds the image's size and base
// address and, at +0x150, the file's AES key (encrypted with the retail key). Optional header 0x3FF is the file format
// ({size, encryption, compression}, then the basic compression's blocks: {data size, zero size}); 0x2FF lists the
// resources ({size}, then {char name[8], address, size}).

#include "install/xex.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <format>

#include "core/big_endian.h"

namespace detip::install {

namespace {

constexpr uint32_t kXexMagic = 0x58455832;  // "XEX2"
constexpr uint32_t kHeaderResources = 0x000002FF;
constexpr uint32_t kHeaderFileFormat = 0x000003FF;
constexpr size_t kSecurityImageSize = 0x004;
constexpr size_t kSecurityBase = 0x110;
constexpr size_t kSecurityKey = 0x150;
constexpr uint16_t kEncryptionNone = 0;
constexpr uint16_t kCompressionNone = 0;
constexpr uint16_t kCompressionBasic = 1;

// The key the retail XEX files' keys are encrypted with.
constexpr std::array<uint8_t, 16> kRetailKey = {0x20, 0xB1, 0x85, 0xA5, 0x9D, 0x28, 0xFD, 0xC3, 0x40, 0x58, 0x3F, 0xBB, 0x08, 0x96, 0xBF, 0x91};

uint16_t Load16(const uint8_t* p) {
  return uint16_t((p[0] << 8) | p[1]);
}

// AES-128 decryption (FIPS 197), its tables made from the field's definition rather than written out.
class Aes128 {
 public:
  explicit Aes128(const uint8_t key[16]) {
    MakeTables();
    std::memcpy(round_keys_.data(), key, 16);
    constexpr uint8_t kRcon[10] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1B, 0x36};
    for (size_t i = 16, r = 0; i < round_keys_.size(); i += 4) {
      uint8_t t[4] = {round_keys_[i - 4], round_keys_[i - 3], round_keys_[i - 2], round_keys_[i - 1]};
      if (i % 16 == 0) {
        const uint8_t first = t[0];
        t[0] = uint8_t(sbox_[t[1]] ^ kRcon[r++]);
        t[1] = sbox_[t[2]];
        t[2] = sbox_[t[3]];
        t[3] = sbox_[first];
      }
      for (size_t k = 0; k < 4; ++k) round_keys_[i + k] = uint8_t(round_keys_[i - 16 + k] ^ t[k]);
    }
  }

  void DecryptBlock(uint8_t block[16]) const {
    AddRoundKey(block, 10);
    for (int round = 9; round >= 1; --round) {
      InvShiftRows(block);
      InvSubBytes(block);
      AddRoundKey(block, round);
      InvMixColumns(block);
    }
    InvShiftRows(block);
    InvSubBytes(block);
    AddRoundKey(block, 0);
  }

 private:
  static uint8_t Mul(uint8_t a, uint8_t b) {
    uint8_t product = 0;
    while (b != 0) {
      if (b & 1) product ^= a;
      a = uint8_t((a << 1) ^ ((a & 0x80) ? 0x1B : 0));
      b >>= 1;
    }
    return product;
  }

  void MakeTables() {
    for (int x = 0; x < 256; ++x) {
      uint8_t inverse = 0;
      for (int y = 1; y < 256 && x != 0; ++y) {
        if (Mul(uint8_t(x), uint8_t(y)) == 1) {
          inverse = uint8_t(y);
          break;
        }
      }
      uint8_t s = inverse;
      for (int k = 1; k <= 4; ++k) s ^= uint8_t((inverse << k) | (inverse >> (8 - k)));
      s ^= 0x63;
      sbox_[x] = s;
      inv_sbox_[s] = uint8_t(x);
    }
  }

  void AddRoundKey(uint8_t* block, int round) const {
    for (int i = 0; i < 16; ++i) block[i] ^= round_keys_[size_t(round) * 16 + i];
  }

  void InvSubBytes(uint8_t* block) const {
    for (int i = 0; i < 16; ++i) block[i] = inv_sbox_[block[i]];
  }

  // The state is column major: byte i is row i % 4 of column i / 4. Row r moves r columns right.
  static void InvShiftRows(uint8_t* block) {
    uint8_t copy[16];
    std::memcpy(copy, block, 16);
    for (int row = 1; row < 4; ++row) {
      for (int column = 0; column < 4; ++column) block[((column + row) % 4) * 4 + row] = copy[column * 4 + row];
    }
  }

  static void InvMixColumns(uint8_t* block) {
    for (int c = 0; c < 4; ++c) {
      uint8_t* column = block + c * 4;
      const uint8_t a0 = column[0], a1 = column[1], a2 = column[2], a3 = column[3];
      column[0] = uint8_t(Mul(a0, 0x0E) ^ Mul(a1, 0x0B) ^ Mul(a2, 0x0D) ^ Mul(a3, 0x09));
      column[1] = uint8_t(Mul(a0, 0x09) ^ Mul(a1, 0x0E) ^ Mul(a2, 0x0B) ^ Mul(a3, 0x0D));
      column[2] = uint8_t(Mul(a0, 0x0D) ^ Mul(a1, 0x09) ^ Mul(a2, 0x0E) ^ Mul(a3, 0x0B));
      column[3] = uint8_t(Mul(a0, 0x0B) ^ Mul(a1, 0x0D) ^ Mul(a2, 0x09) ^ Mul(a3, 0x0E));
    }
  }

  std::array<uint8_t, 256> sbox_{};
  std::array<uint8_t, 256> inv_sbox_{};
  std::array<uint8_t, 176> round_keys_{};
};

// CBC decryption with a zero IV, carried on across calls (the image's blocks are one stream).
class CbcDecryptor {
 public:
  explicit CbcDecryptor(const uint8_t key[16]) : aes_(key) {}

  // Whole 16 byte blocks of `size` (a block's tail past them is copied as it is, which a retail image never has).
  void Decrypt(const uint8_t* in, uint8_t* out, size_t size) {
    size_t i = 0;
    for (; i + 16 <= size; i += 16) {
      std::array<uint8_t, 16> cipher;
      std::memcpy(cipher.data(), in + i, 16);
      uint8_t block[16];
      std::memcpy(block, cipher.data(), 16);
      aes_.DecryptBlock(block);
      for (int k = 0; k < 16; ++k) out[i + k] = uint8_t(block[k] ^ iv_[k]);
      iv_ = cipher;
    }
    std::memcpy(out + i, in + i, size - i);
  }

 private:
  Aes128 aes_;
  std::array<uint8_t, 16> iv_{};
};

// An optional header's value (or the offset of its data), by its key.
std::optional<uint32_t> OptionalHeader(std::span<const uint8_t> xex, uint32_t key) {
  const uint32_t count = native::LoadBig32(xex.data() + 20);
  for (uint32_t i = 0; i < count && 24 + size_t(i + 1) * 8 <= xex.size(); ++i) {
    const uint8_t* entry = xex.data() + 24 + size_t(i) * 8;
    if (native::LoadBig32(entry) == key) return native::LoadBig32(entry + 4);
  }
  return std::nullopt;
}

// The image, decrypted and rebuilt from its blocks.
std::optional<std::vector<uint8_t>> Image(std::span<const uint8_t> xex, std::string* why) {
  const uint32_t imageAt = native::LoadBig32(xex.data() + 8);
  const uint32_t securityAt = native::LoadBig32(xex.data() + 16);
  const std::optional<uint32_t> formatAt = OptionalHeader(xex, kHeaderFileFormat);
  if (!formatAt || securityAt + kSecurityKey + 16 > xex.size() || *formatAt + 8 > xex.size() || imageAt > xex.size()) {
    *why = "its headers are cut short";
    return std::nullopt;
  }
  const uint8_t* format = xex.data() + *formatAt;
  const uint32_t formatSize = native::LoadBig32(format);
  const uint16_t encryption = Load16(format + 4);
  const uint16_t compression = Load16(format + 6);
  if (compression != kCompressionNone && compression != kCompressionBasic) {
    *why = std::format("its image is compressed in a way this does not read ({})", compression);
    return std::nullopt;
  }
  const uint32_t imageSize = native::LoadBig32(xex.data() + securityAt + kSecurityImageSize);
  uint8_t key[16];
  std::memcpy(key, xex.data() + securityAt + kSecurityKey, 16);
  Aes128(kRetailKey.data()).DecryptBlock(key);
  CbcDecryptor decryptor(key);

  std::vector<uint8_t> image;
  image.reserve(imageSize);
  const uint8_t* source = xex.data() + imageAt;
  const size_t available = xex.size() - imageAt;
  auto append = [&](size_t offset, size_t size) {
    const size_t at = image.size();
    image.resize(at + size);
    if (encryption == kEncryptionNone) {
      std::memcpy(image.data() + at, source + offset, size);
    } else {
      decryptor.Decrypt(source + offset, image.data() + at, size);
    }
  };
  if (compression == kCompressionNone) {
    append(0, std::min<size_t>(available, imageSize));
  } else {
    size_t offset = 0;
    for (uint32_t at = 8; at + 8 <= formatSize && *formatAt + at + 8 <= xex.size(); at += 8) {
      const uint32_t dataSize = native::LoadBig32(format + at);
      const uint32_t zeroSize = native::LoadBig32(format + at + 4);
      if (offset + dataSize > available) {
        *why = "its image's blocks run past the end of the file";
        return std::nullopt;
      }
      append(offset, dataSize);
      offset += dataSize;
      image.resize(image.size() + zeroSize, 0);
    }
  }
  if (image.size() < 2 || image[0] != 'M' || image[1] != 'Z') {
    *why = "its image does not decrypt to a PE (not a retail XEX?)";
    return std::nullopt;
  }
  return image;
}

}  // namespace

std::optional<std::vector<uint8_t>> XexResource(std::span<const uint8_t> xex, std::string_view name, std::string* why) {
  if (xex.size() < 24 || native::LoadBig32(xex.data()) != kXexMagic) {
    *why = "not an XEX2 file";
    return std::nullopt;
  }
  const std::optional<uint32_t> resourcesAt = OptionalHeader(xex, kHeaderResources);
  const uint32_t securityAt = native::LoadBig32(xex.data() + 16);
  if (!resourcesAt || *resourcesAt + 4 > xex.size() || securityAt + kSecurityBase + 4 > xex.size()) {
    *why = "it lists no resources";
    return std::nullopt;
  }
  const uint32_t base = native::LoadBig32(xex.data() + securityAt + kSecurityBase);
  const uint32_t listSize = native::LoadBig32(xex.data() + *resourcesAt);
  std::optional<std::pair<uint32_t, uint32_t>> found;
  for (uint32_t at = 4; at + 16 <= listSize && *resourcesAt + at + 16 <= xex.size(); at += 16) {
    const uint8_t* entry = xex.data() + *resourcesAt + at;
    const char* const chars = reinterpret_cast<const char*>(entry);
    const std::string_view entryName(chars, size_t(std::find(chars, chars + 8, '\0') - chars));
    if (entryName == name) found = {{native::LoadBig32(entry + 8), native::LoadBig32(entry + 12)}};
  }
  if (!found) {
    *why = std::format("it has no resource {}", name);
    return std::nullopt;
  }
  const std::optional<std::vector<uint8_t>> image = Image(xex, why);
  if (!image) {
    return std::nullopt;
  }
  const auto [address, size] = *found;
  if (address < base || size_t(address - base) + size > image->size()) {
    *why = std::format("its resource {} lies outside its image", name);
    return std::nullopt;
  }
  return std::vector<uint8_t>(image->begin() + (address - base), image->begin() + (address - base) + size);
}

}  // namespace detip::install
