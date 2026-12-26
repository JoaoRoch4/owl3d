// SPDX-License-Identifier: BSD-3-Clause

#include "ziparchive.h"

#include <zlib.h>

#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>

namespace owl3d {

namespace {

// The marks the parts of a .zip begin with (PKWARE's APPNOTE.TXT).
constexpr std::uint32_t kLocal = 0x04034b50;
constexpr std::uint32_t kCentral = 0x02014b50;
constexpr std::uint32_t kEnd = 0x06054b50;
constexpr std::uint32_t kEnd64 = 0x06064b50;
constexpr std::uint32_t kLocator64 = 0x07064b50;

constexpr std::size_t kLocalSize = 30;
constexpr std::size_t kCentralSize = 46;
constexpr std::size_t kEndSize = 22;
constexpr std::size_t kLocator64Size = 20;

constexpr std::uint16_t kStored = 0;
constexpr std::uint16_t kDeflated = 8;
/** A number that is in the zip64 part instead. */
constexpr std::uint32_t kElsewhere = std::numeric_limits<std::uint32_t>::max();

/** A part of the file, whose numbers are 0 past its end. */
class Part {
 public:
  explicit Part(std::span<const std::byte> bytes) : bytes_(bytes) {}

  template <typename T>
  [[nodiscard]] T number(std::size_t at) const {
    T value{};
    if (at <= bytes_.size() && bytes_.size() - at >= sizeof(T)) {
      std::memcpy(&value, bytes_.data() + at, sizeof(T));
    }
    if constexpr (std::endian::native == std::endian::big) {
      value = std::byteswap(value);
    }
    return value;
  }
  [[nodiscard]] std::uint16_t two(std::size_t at) const {
    return number<std::uint16_t>(at);
  }
  [[nodiscard]] std::uint32_t four(std::size_t at) const {
    return number<std::uint32_t>(at);
  }
  [[nodiscard]] std::uint64_t eight(std::size_t at) const {
    return number<std::uint64_t>(at);
  }
  [[nodiscard]] std::size_t size() const { return bytes_.size(); }
  /** What is from at on; nothing if it ends before. */
  [[nodiscard]] Part from(std::uint64_t at) const {
    return Part(at <= bytes_.size() ? bytes_.subspan(at)
                                    : std::span<const std::byte>{});
  }
  [[nodiscard]] std::span<const std::byte> first(std::uint64_t count) const {
    return count <= bytes_.size() ? bytes_.first(count)
                                  : std::span<const std::byte>{};
  }

 private:
  std::span<const std::byte> bytes_;
};

/** Where the list of files is, and how many it has. */
struct Directory {
  std::uint64_t at = 0;
  std::uint64_t count = 0;
};

std::optional<Directory> directoryOf(const Part& file) {
  if (file.size() < kEndSize) return std::nullopt;
  // The end is last, but for a comment of up to 64 KB.
  const std::size_t last = file.size() - kEndSize;
  const std::size_t furthest =
      last -
      std::min<std::size_t>(last, std::numeric_limits<std::uint16_t>::max());
  std::size_t end = last + 1;
  while (end > furthest && file.four(end - 1) != kEnd) --end;
  if (end == furthest) return std::nullopt;
  --end;
  Directory made{.at = file.four(end + 16), .count = file.two(end + 10)};
  if (end >= kLocator64Size && file.four(end - kLocator64Size) == kLocator64) {
    const Part large = file.from(file.eight(end - kLocator64Size + 8));
    if (large.four(0) != kEnd64) return std::nullopt;
    made = {.at = large.eight(48), .count = large.eight(32)};
  }
  return made;
}

/** The numbers that didn't fit: those of entry that say so, in this order. */
void readLarge(const Part& extra, std::size_t size, ZipArchive::Entry& entry) {
  constexpr std::uint16_t kZip64 = 1;
  std::size_t at = 0;
  while (at + 4 <= size) {
    const std::size_t length = extra.two(at + 2);
    if (extra.two(at) == kZip64) {
      std::size_t next = at + 4;
      for (std::uint64_t* const number :
           {&entry.size, &entry.packed, &entry.header}) {
        if (*number != kElsewhere || next + 8 > at + 4 + length) continue;
        *number = extra.eight(next);
        next += 8;
      }
      return;
    }
    at += 4 + length;
  }
}

std::optional<ZipArchive::Bytes> inflated(std::span<const std::byte> packed,
                                          std::uint64_t size) {
  z_stream stream{};
  // Negative: with no header of zlib's own.
  if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) return std::nullopt;
  ZipArchive::Bytes made(size);
  // zlib takes 32 bits at a time, and never writes on what it reads.
  constexpr std::size_t kMost = std::size_t{1} << 30U;
  int result = Z_OK;
  std::size_t taken = 0;
  std::size_t given = 0;
  while (result == Z_OK) {
    const std::size_t in = std::min(packed.size() - taken, kMost);
    const std::size_t out = std::min(made.size() - given, kMost);
    stream.next_in = std::bit_cast<Bytef*>(packed.data() + taken);
    stream.avail_in = static_cast<uInt>(in);
    stream.next_out = std::bit_cast<Bytef*>(made.data() + given);
    stream.avail_out = static_cast<uInt>(out);
    result = inflate(&stream, Z_NO_FLUSH);
    const std::size_t read = in - stream.avail_in;
    const std::size_t written = out - stream.avail_out;
    taken += read;
    given += written;
    if (read == 0 && written == 0) break;
  }
  inflateEnd(&stream);
  if (result != Z_STREAM_END || given != made.size()) return std::nullopt;
  return made;
}

std::uint32_t crcOf(std::span<const std::byte> bytes) {
  return static_cast<std::uint32_t>(
      crc32_z(0, std::bit_cast<const Bytef*>(bytes.data()), bytes.size()));
}

}  // namespace

std::optional<ZipArchive> ZipArchive::open(std::span<const std::byte> bytes) {
  const Part file(bytes);
  const auto directory = directoryOf(file);
  if (!directory) return std::nullopt;
  ZipArchive made(bytes);
  std::uint64_t at = directory->at;
  for (std::uint64_t i = 0; i < directory->count; ++i) {
    const Part header = file.from(at);
    if (header.size() < kCentralSize || header.four(0) != kCentral) {
      return std::nullopt;
    }
    const std::size_t name = header.two(28);
    const std::size_t extra = header.two(30);
    const std::size_t whole = kCentralSize + name + extra + header.two(32);
    if (header.size() < whole) return std::nullopt;
    constexpr unsigned kPassword = 1;
    Entry entry{.name = {},
                .size = header.four(24),
                .packed = header.four(20),
                .header = header.four(42),
                .crc = header.four(16),
                .method = header.two(10),
                .secret = (header.two(8) & kPassword) != 0};
    for (const std::byte letter : header.from(kCentralSize).first(name)) {
      entry.name.push_back(std::to_integer<char>(letter));
    }
    // Some of Windows' write their own.
    std::ranges::replace(entry.name, '\\', '/');
    readLarge(header.from(kCentralSize + name), extra, entry);
    made.entries_.push_back(std::move(entry));
    at += whole;
  }
  return made;
}

std::optional<ZipArchive::Bytes> ZipArchive::read(const Entry& entry,
                                                  std::uint64_t most) const {
  if (entry.secret || entry.size > most) return std::nullopt;
  const Part header = Part(file_).from(entry.header);
  if (header.four(0) != kLocal) return std::nullopt;
  const Part after = header.from(kLocalSize + header.two(26) + header.two(28));
  const auto packed = after.first(entry.packed);
  if (packed.size() != entry.packed) return std::nullopt;
  std::optional<Bytes> made;
  if (entry.method == kStored && entry.size == entry.packed) {
    made.emplace(packed.begin(), packed.end());
  } else if (entry.method == kDeflated) {
    // No byte becomes more than 1032: a broken size asks for no memory.
    constexpr std::uint64_t kMostEach = 1032;
    if (entry.size / kMostEach > packed.size()) return std::nullopt;
    made = inflated(packed, entry.size);
  }
  if (!made || crcOf(*made) != entry.crc) return std::nullopt;
  return made;
}

}  // namespace owl3d
