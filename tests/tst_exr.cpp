// SPDX-License-Identifier: BSD-3-Clause

// owl::image's EXR and PNG, which tools/assets reads and writes: only with
// OWL3D_TOOLS.

#include <owl/image/decoder.h>
#include <owl/image/exr.h>
#include <owl/image/write.h>
#include <owl/texture/texture.h>

#include <QByteArray>
#include <QTest>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <span>
#include <utility>
#include <vector>

namespace {

using owl::image::ErrorKind;
using owl::image::ExrImg;
using owl::image::ExrProcessing;
using owl::image::ExrTex;
using owl::image::ExrValues;
using owl::image::Pixels;

/** 4x2 of one channel, "V": 0, 0.25, 0.5, 1; 2, -1, 0.75, 0.125. */
constexpr const char* kOneChannel =
    "di8xAQIAAABjaGFubmVscwBjaGxpc3QAEwAAAFYAAQAAAAAAAAABAAAAAQAAAABjb21wcm"
    "Vzc2lvbgBjb21wcmVzc2lvbgABAAAAA2RhdGFXaW5kb3cAYm94MmkAEAAAAAAAAAAAAAAA"
    "AwAAAAEAAABkaXNwbGF5V2luZG93AGJveDJpABAAAAAAAAAAAAAAAAMAAAABAAAAbGluZU"
    "9yZGVyAGxpbmVPcmRlcgABAAAAAHBpeGVsQXNwZWN0UmF0aW8AZmxvYXQABAAAAAAAgD9z"
    "Y3JlZW5XaW5kb3dDZW50ZXIAdjJmAAgAAAAAAAAAAAAAAHNjcmVlbldpbmRvd1dpZHRoAG"
    "Zsb2F0AAQAAAAAAIA/dHlwZQBzdHJpbmcADQAAAHNjYW5saW5laW1hZ2UAOgEAAAAAAAAA"
    "AAAAEAAAAAAAADQAOAA8AEAAvAA6ADA=";

std::vector<std::byte> oneChannel() {
  const QByteArray file = QByteArray::fromBase64(kOneChannel);
  const auto bytes = std::as_bytes(std::span(file));
  return {bytes.begin(), bytes.end()};
}

/** Every code there is in each color, a row for each alpha. */
Pixels allCodes(std::span<const int> alphas) {
  Pixels made = Pixels::make({256, static_cast<int>(alphas.size())});
  for (int y = 0; y < made.size.height; ++y) {
    const int alpha = alphas[static_cast<std::size_t>(y)];
    for (int x = 0; x < 256; ++x) {
      std::byte* texel = made.row(y) + (static_cast<std::size_t>(x) * 4);
      // Premultiplied: no color is over the alpha.
      texel[0] = static_cast<std::byte>(x * alpha / 255);
      texel[1] = static_cast<std::byte>((255 - x) * alpha / 255);
      texel[2] = static_cast<std::byte>(((x * 7) % 256) * alpha / 255);
      texel[3] = static_cast<std::byte>(alpha);
    }
  }
  return made;
}

/** The most a byte of one is from the other's. */
int furthest(const Pixels& one, const Pixels& other) {
  if (one.size != other.size) return 256;
  int most = 0;
  for (int y = 0; y < one.size.height; ++y) {
    for (std::size_t i = 0; i < static_cast<std::size_t>(one.size.width) * 4;
         ++i) {
      most = std::max(most, std::abs(std::to_integer<int>(one.row(y)[i]) -
                                     std::to_integer<int>(other.row(y)[i])));
    }
  }
  return most;
}

}  // namespace

class TestExr : public QObject {
  Q_OBJECT

 private slots:
  void aFileGivesItsPixelsBack_data() {
    QTest::addColumn<bool>("light");
    QTest::newRow("numbers") << false;
    QTest::newRow("light") << true;
  }
  void aFileGivesItsPixelsBack() {
    QFETCH(const bool, light);
    const ExrProcessing processing(light ? ExrValues::kLight
                                         : ExrValues::kNumbers);
    const std::array opaque{255};
    const Pixels pixels = allCodes(opaque);
    const auto file = ExrImg::store(processing.texture(pixels));
    QVERIFY2(file.has_value(), file ? "" : file.error().message.c_str());
    QVERIFY(ExrImg::looksLike(file->bytes()));
    const auto again =
        ExrImg::read({file->bytes().begin(), file->bytes().end()});
    QVERIFY(again.has_value());
    QVERIFY(again->size() == pixels.size);
    const auto texture = again->decode();
    QVERIFY(texture.has_value());
    QCOMPARE(texture->byteCount(), std::size_t{256 * 8});
    QCOMPARE(furthest(processing.pixels(*texture), pixels), 0);
  }

  // The color is multiplied by the alpha, in another curve in each.
  void aPaneKeepsItsColorAndAlpha() {
    const ExrProcessing processing(ExrValues::kLight);
    const std::array alphas{0, 40, 128, 254, 255};
    const Pixels pixels = allCodes(alphas);
    const auto file = ExrImg::store(processing.texture(pixels));
    QVERIFY(file.has_value());
    const auto texture = file->decode();
    QVERIFY(texture.has_value());
    QVERIFY(furthest(processing.pixels(*texture), pixels) <= 1);
  }

  void lightGoesThroughTheScreensCurve() {
    ExrTex texture({3, 1});
    texture.texels()[0] = {0x3800, 0x3C00, 0x4000, 0x3C00};  // 0.5, 1, 2
    texture.texels()[1] = {0xBC00, 0x7C00, 0xFC00, 0x3C00};  // -1, inf, -inf
    texture.texels()[2] = {0x7E00, 0x0000, 0x8000, 0x3C00};  // no number, 0, -0
    const auto texel = [](const Pixels& pixels, std::size_t x) {
      std::array<int, 4> made{};
      std::ranges::transform(std::span(pixels.row(0) + (x * 4), 4),
                             made.begin(), &std::to_integer<int>);
      return made;
    };
    const Pixels light = ExrProcessing(ExrValues::kLight).pixels(texture);
    QCOMPARE(texel(light, 0), (std::array{188, 255, 255, 255}));
    QCOMPARE(texel(light, 1), (std::array{0, 255, 0, 255}));
    QCOMPARE(texel(light, 2), (std::array{0, 0, 0, 255}));
    const Pixels numbers = ExrProcessing(ExrValues::kNumbers).pixels(texture);
    QCOMPARE(texel(numbers, 0), (std::array{128, 255, 255, 255}));
  }

  // As a height's or a roughness's.
  void oneChannelIsInAllThreeColors() {
    const auto file = ExrImg::read(oneChannel());
    QVERIFY2(file.has_value(), file ? "" : file.error().message.c_str());
    QVERIFY(file->size() == (owl::image::Size{4, 2}));
    const auto texture = file->decode();
    QVERIFY2(texture.has_value(),
             texture ? "" : texture.error().message.c_str());
    const Pixels pixels = ExrProcessing(ExrValues::kNumbers).pixels(*texture);
    const std::array<std::array<int, 4>, 2> wanted{
        {{0, 64, 128, 255}, {255, 0, 191, 32}}};
    for (int y = 0; y < 2; ++y) {
      for (std::size_t x = 0; x < 4; ++x) {
        const std::byte* texel = pixels.row(y) + (x * 4);
        for (std::size_t c = 0; c < 3; ++c) {
          QCOMPARE(std::to_integer<int>(texel[c]),
                   wanted.at(static_cast<std::size_t>(y)).at(x));
        }
        QCOMPARE(std::to_integer<int>(texel[3]), 255);
      }
    }
  }

  void aBrokenFileIsAnError() {
    const std::vector<std::byte> whole = oneChannel();
    // Cut anywhere, it is refused when read or when decoded, never a crash.
    for (std::size_t size = 0; size < whole.size(); ++size) {
      const auto file = ExrImg::read(
          {whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(size)});
      if (!file) continue;
      QVERIFY2(!file->decode().has_value(), qPrintable(QString::number(size)));
    }
    const auto other = ExrImg::read(std::vector<std::byte>(64));
    QVERIFY(!other.has_value());
    QCOMPARE(other.error().kind, ErrorKind::kUnknownFormat);
    QVERIFY(!ExrImg::store(ExrTex({0, 5})).has_value());
    QVERIFY(ExrProcessing(ExrValues::kLight).pixels(ExrTex({})).empty());
  }

  // A sky's light, which 8 bits can't hold: the user, 2026-12-26: "é para usar
  // EXR".
  void aKtx2KeepsLightBrighterThanWhite() {
    using owl::texture::Gpu;
    using owl::texture::KtxImg;
    ExrTex sky({5, 3});
    std::ranges::fill(sky.texels(), ExrTex::Texel{0x3800, 0xBC00, 0, 0x3C00});
    sky.texels()[0] = {0x7BFF, 0x4900, 0x3C00, 0x3C00};  // 65504, 10, 1
    const auto levels = owl::texture::floats(sky);
    QVERIFY(levels.has_value());
    QCOMPARE(levels->format(), Gpu::kRgba16f);
    QCOMPARE(levels->levels().size(), std::size_t{3});  // 5x3, 2x1, 1x1
    QCOMPARE(levels->byteCount(), std::size_t{(15 + 2 + 1) * 8});
    const auto file = KtxImg::store(*levels);
    QVERIFY2(file.has_value(), file ? "" : file.error().message.c_str());
    // Only as it is: 8 bits would lose it without a word.
    QVERIFY(!file->transcode(Gpu::kRgba8, 0).has_value());
    QVERIFY(!file->transcode(Gpu::kAstc4x4, 0).has_value());
    const auto again = file->transcode(Gpu::kRgba16f, 0);
    QVERIFY(again.has_value());
    const auto back = owl::texture::exrOf(*again);
    QVERIFY(back.has_value());
    QVERIFY(std::ranges::equal(back->texels(), std::as_const(sky).texels()));
    QVERIFY(!owl::texture::exrOf(*again, 3).has_value());

    const auto pixels = owl::texture::compress(allCodes(std::array{255}));
    QVERIFY(pixels.has_value());
    QVERIFY(!owl::texture::exrOf(*pixels).has_value());
    QVERIFY(!KtxImg::store(*pixels)->transcode(Gpu::kRgba16f, 0).has_value());
    QVERIFY(!owl::texture::floats(ExrTex({})).has_value());
  }

  void aSmallerLevelIsTheMeanOfWhatItCovers() {
    ExrTex texture({4, 2});
    // 1 and 3 on the left, -2 and 0 on the right.
    const std::array<ExrTex::Half, 8> red{0x3C00, 0x4200, 0xC000, 0,
                                          0x3C00, 0x4200, 0xC000, 0};
    for (std::size_t i = 0; i < red.size(); ++i) {
      texture.texels()[i] = {red.at(i), 0x7BFF, 0, 0x3C00};
    }
    const ExrTex half = ExrProcessing::halved(texture);
    QVERIFY(half.size() == (owl::image::Size{2, 1}));
    QVERIFY((half.texels()[0] == ExrTex::Texel{0x4000, 0x7BFF, 0, 0x3C00}));
    QVERIFY((half.texels()[1] == ExrTex::Texel{0xBC00, 0x7BFF, 0, 0x3C00}));
    const ExrTex last = ExrProcessing::halved(half);
    QVERIFY(last.size() == (owl::image::Size{1, 1}));
    QCOMPARE(last.texels()[0][0], ExrTex::Half{0x3800});  // 0.5
  }

  void aPngGivesItsPixelsBack() {
    const std::array alphas{255, 128};
    for (const std::size_t rows : {1U, 2U}) {
      const Pixels pixels = allCodes(std::span(alphas).first(rows));
      const auto png = owl::image::toPng(pixels);
      QVERIFY(png.has_value());
      const auto decoder = owl::image::open(*png);
      QVERIFY(decoder.has_value());
      QVERIFY((*decoder)->size() == pixels.size);
      const auto back = (*decoder)->read(
          {.x = 0, .y = 0, .width = 256, .height = pixels.size.height},
          pixels.size);
      QVERIFY(back.has_value());
      QVERIFY(furthest(*back, pixels) <= (rows == 1 ? 0 : 1));
    }
    QVERIFY(!owl::image::toPng({}).has_value());
  }
};

QTEST_MAIN(TestExr)
#include "tst_exr.moc"
