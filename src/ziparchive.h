// SPDX-License-Identifier: BSD-3-Clause

#ifndef ZIPARCHIVE_H
#define ZIPARCHIVE_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace owl3d {

/**
 * The files in a .zip, zip64 ones too: Poly Haven's are, and Qt's own
 * QZipReader reads none of those. What is stored or deflated; no passwords.
 */
class ZipArchive {
 public:
  using Bytes = std::vector<std::byte>;

  struct Entry {
    std::string name; /**< With its folders, by /. */
    std::uint64_t size = 0;
    // Where it is, and how.
    std::uint64_t packed = 0;
    std::uint64_t header = 0;
    std::uint32_t crc = 0;
    std::uint16_t method = 0;
    bool secret = false; /**< It has a password. */
  };

  /** file must outlive it. Nothing if it is no whole .zip. */
  [[nodiscard]] static std::optional<ZipArchive> open(
      std::span<const std::byte> file);

  [[nodiscard]] const std::vector<Entry>& entries() const { return entries_; }
  /** All of one of entries(), if it is as it was packed and no larger than
   * most. */
  [[nodiscard]] std::optional<Bytes> read(const Entry& entry,
                                          std::uint64_t most) const;

 private:
  explicit ZipArchive(std::span<const std::byte> file) : file_(file) {}

  std::span<const std::byte> file_;
  std::vector<Entry> entries_;
};

}  // namespace owl3d

#endif  // ZIPARCHIVE_H
