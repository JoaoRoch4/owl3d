// SPDX-License-Identifier: BSD-3-Clause

// owl::str, owl-stl's text in whatever a function asks for: its tests are
// where it is used.

#include <owl/external/qt/core/str.h>
#include <owl/str.h>

#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <cstddef>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>

using owl::str;

namespace {

/** 2 bytes, 3 and 4; in UTF-16 the owl is a pair. */
constexpr std::u8string_view kText = u8"maçã € 🦉";
constexpr const char16_t* kWide = u"maçã € 🦉";

std::size_t lengthOf(wchar_t* text) {
  std::size_t length = 0;
  while (text[length] != 0) ++length;
  return length;
}
qsizetype sizeOf(const QString& text) { return text.size(); }
std::string ended(const std::string& text) { return text + "."; }

}  // namespace

class TestStr : public QObject {
  Q_OBJECT

 private slots:
  void oneTextIsTheSameInEveryKind() {
    const str<char> bytes(kText);
    QCOMPARE(bytes.size(), std::size_t{15});
    QVERIFY(str<char16_t>(bytes) == kWide);
    QCOMPARE(str<char32_t>(bytes).size(), std::size_t{8});
    QVERIFY(str<wchar_t>(bytes) == L"maçã € 🦉");
    QVERIFY(str<char8_t>(str<wchar_t>(bytes)) == kText);
    QVERIFY(str(kText).utf8() == bytes);
    QVERIFY(bytes.to<char16_t>().to<char>() == bytes);
  }

  void itGoesWhereItsStringDoes() {
    QCOMPARE(lengthOf(str<wchar_t*>("abc")), std::size_t{3});
    QCOMPARE(ended(str<char>(L"ç")), std::string("\xC3\xA7."));
    QCOMPARE(std::string_view(str<std::string_view>(L"ç")).size(),
             std::size_t{2});
    QCOMPARE(std::format("[{:>4}]", str(L"ab")), std::string("[  ab]"));
    str name = "a";
    name += str(L"b");
    QVERIFY(name.starts_with(str("a")) && name.utf8() == "ab");
  }

  void aQStringIsOneMore() {
    const QString qt = QString::fromUtf16(kWide);
    QCOMPARE(str<QString>(kText), qt);
    QCOMPARE(str<QString>(str(qt)), qt);
    QCOMPARE(str(qt).utf8(), qt.toStdString());
    QCOMPARE(sizeOf(str<QString>("abc")), qsizetype{3});
    QVERIFY(str<char>(QString()).empty());
  }

  void aPathWithAccentsIsFound() {
    const QTemporaryDir folder;
    QFile file(folder.filePath("ação 🦉.txt"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    const std::filesystem::path here(str(folder.path()));
    QVERIFY(std::filesystem::exists(here / str(u8"ação 🦉.txt")));
    QCOMPARE(str<QString>(here / str(L"ação 🦉.txt")), file.fileName());
  }

  void whatIsBrokenIsMarked_data() {
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<QString>("wanted");
    const QString mark(QChar(0xFFFD));
    QTest::newRow("begins nothing") << QByteArray("a\xFFz") << 'a' + mark + 'z';
    QTest::newRow("cut short") << QByteArray("\xE2\x82") << mark;
    QTest::newRow("cut by another") << QByteArray("\xE2\x82z") << mark + 'z';
    QTest::newRow("too long") << QByteArray("\xE0\x80\x80") << mark;
    QTest::newRow("half a pair") << QByteArray("\xED\xA0\x80") << mark;
    QTest::newRow("past the last") << QByteArray("\xF4\x90\x80\x80") << mark;
  }
  void whatIsBrokenIsMarked() {
    QFETCH(const QByteArray, bytes);
    QFETCH(const QString, wanted);
    QCOMPARE(str<QString>(bytes.constData()), wanted);
    // The same kind is copied, broken or not: a file's name is what it is.
    QCOMPARE(str<char>(bytes.constData()), bytes.toStdString());
  }

  void aPairIsWhole() {
    QVERIFY(str<char32_t>(std::u16string{0xD83E, u'b'}) == U"\uFFFDb");
    QVERIFY(str<char32_t>(std::u16string{0xDD89}) == U"\uFFFD");
    QVERIFY(str<char>(static_cast<const wchar_t*>(nullptr)).empty());
  }
};

QTEST_GUILESS_MAIN(TestStr)
#include "tst_str.moc"
