#include "Machine/ModelTables.hpp"

#include "Board/Sc61860Lcd.hpp"

namespace c1403 {

namespace {

// The character generator: code c at 4100 + 5(c - 20) in bank 09, byte 0 the
// rightmost column; outside the Japanese mode 5C and 7E show the glyphs at
// 4484 (backslash) and 447F (tilde) [ROM:pc1403/extrom09.bin@44D7]. The
// PC-1401's, at 807F in its BASIC ROM, has the same glyphs for 20-5F and
// none above [ROM:pc1401/bas-1401.rom@807F]; its 5C is the yen sign.
constexpr GlyphRun kPc1403Glyphs[] = {{0x4105, U'!', 0x3B}, {0x4484, U'\\'}, {0x4231, U']', 0x21}, {0x447F, U'~'}};
constexpr GlyphRun kPc1401Glyphs[] = {{0x8084, U'!', 0x3B}, {0x81AB, U'¥'}, {0x81B0, U']', 3}};
// The PC-1403's font reads the PC-1401's display as well; the PC-1401's
// where only its ROM is there. The PC-1460's bank 01 has the PC-1403's.
constexpr GlyphSource kPc140xSources[] = {{"PC1403-BANK09.bin", 0x4000, true, kPc1403Glyphs},
                                          {"PC1460-BANK01.bin", 0x4000, true, kPc1403Glyphs},
                                          {"PC1401-BASIC.bin", 0x8000, true, kPc1401Glyphs}};

// The PC-1360's: code c at 418B + 5(c - 20) in bank 1, byte 0 the leftmost
// column; the export model draws 5C from 4500 (backslash) and 7E from 44FB
// (tilde) [ROM:pc1360/B1-1360.rom@44EC]. Both ROM versions have the same
// glyphs at the same addresses.
constexpr GlyphRun kPc1360Glyphs[] = {{0x4190, U'!', 0x3B}, {0x4500, U'\\'}, {0x42BC, U']', 0x21}, {0x44FB, U'~'}};
constexpr GlyphSource kPc1360Sources[] = {{"PC1360-BANK1.bin", 0x4000, false, kPc1360Glyphs},
                                          {"PC1360V2-BANK1.bin", 0x4000, false, kPc1360Glyphs}};

// The PC-1350's, in its BASIC ROM: 20-7F at 808A + 5(c - 20), A0-DF behind
// them, then F0-FC, byte 0 the rightmost column; the export model draws 5C
// from 83F0 (backslash) and 7E from 83EB (tilde), the Japanese one the
// table's yen sign and overline, A0-DF (the katakana) and F0-F4
// [ROM:pc1350/bas-1350.rom@8EEF].
constexpr GlyphRun kPc1350Glyphs[] = {
    {0x808F, U'!', 0x3B}, {0x83F0, U'\\'}, {0x81BB, U']', 0x21}, {0x83EB, U'~'},
    {0x81B6, U'¥'},       {0x8260, U'‾'},
    {0x826F, U'｡', 0x3F},   // A1-DF, the halfwidth katakana
    // F0, which looks like the digit 0, to FC
    {0x83AA, U'0'}, {0x83AF, U'年'}, {0x83B4, U'月'}, {0x83B9, U'日'}, {0x83BE, U'円'}, {0x83C3, U'♠'}, {0x83C8, U'♥'},
    {0x83CD, U'♦'}, {0x83D2, U'♣'},  {0x83D7, U'█'},  {0x83DC, U'□'},  {0x83E1, U'π'},  {0x83E6, U'√'}};
constexpr GlyphSource kPc1350Sources[] = {{"PC1350-BASIC.bin", 0x8000, true, kPc1350Glyphs},
                                          {"PC1350V0-BASIC.bin", 0x8000, true, kPc1350Glyphs}};

// The PC-1261's, in its BASIC ROM: 20-7A at 8045 + 5(c - 20), F0-FD at 834C
// + 5(c - F0), byte 0 the rightmost column; 5C is the yen sign, 60 blank, FB
// pi and FC the root [ROM:pc1261/bas-1261.rom@8045].
constexpr GlyphRun kPc1261Glyphs[] = {{0x804A, U'!', 0x3B}, {0x8171, U'¥'}, {0x8176, U']', 3},
                                      {0x818A, U'a', 0x1A}, {0x8383, U'π'}, {0x8388, U'√'}};
constexpr GlyphSource kPc1261Sources[] = {{"PC1261-BASIC.bin", 0x8000, true, kPc1261Glyphs}};

// The PC-1475's: code c at 4213 + 5(c - 20) in bank 1, byte 0 the leftmost
// column; the export model draws 5C from 4619 (backslash) and 7E from 4614
// (tilde) [ROM:pc1475/b1-1475.rom@4263].
constexpr GlyphRun kPc1475Glyphs[] = {{0x4218, U'!', 0x3B}, {0x4619, U'\\'}, {0x4344, U']', 0x21}, {0x4614, U'~'}};
constexpr GlyphSource kPc1475Sources[] = {{"PC1475-BANK1.bin", 0x4000, false, kPc1475Glyphs}};

constexpr CharKey kPc1360Chars[] = {{U':', "colon", false}, {U';', "semicolon", false}, {U'@', "p", true},
                                    {U'√', "o", true},      {U'π', "i", true},          {U'^', "minus", true},
                                    {U'<', "lpar", true},   {U'>', "rpar", true}};
constexpr CharKey kPc1421Chars[] = {{U'(', "rm", false}, {U')', "mplus", false}, {U'π', nullptr, false}};
constexpr CharKey kPc1261Chars[] = {{U'(', "1", true},     {U')', "2", true},   {U',', "o", true},
                                    {U';', "p", true},     {U':', "i", true},   {U'@', "3", true},
                                    {U'π', "0", true},     {U'√', "dot", true}, {U'^', "div", true}};

// The four-bank ROMs, the PC-1403's and the PC-1460's, pass control between
// their banks in code that does nothing else, at the same addresses
// (PC-1403-ROM disasm/pc1403h and disasm/pc1460, the ROMs as Models1403 checks
// them): the internal ROM's far calls, far jumps and fixed entry table
// (1D36-1FCF), the JP 40jj they build at BANK_JP (FF8C-FF8E), and each
// bank's jump vectors and far-call stubs (4000-40FF; the first bank to 420B).
constexpr CodeRange kPc1403Ranges[] = {{0x1D36, 0x1FCF}, {0xFF8C, 0xFF8E}, {0x4000, 0x40FF}, {0x4100, 0x420B, 0x08}};
constexpr CodeRange kPc1460Ranges[] = {{0x1D36, 0x1FCF}, {0xFF8C, 0xFF8E}, {0x4000, 0x40FF}, {0x4100, 0x420B, 0x00}};

// The eight-bank ROMs do the same at addresses of their own: in the CPU ROM
// BANKCALL and BANKJUMP, the call of bank 1 for bank 3, the CALL_BANKn and the
// fixed entry table with its tails; the JP 40jj they build at CALL_JP; and in
// each bank its number, jump vectors and stubs, up to its last JP BANKCALL.
// Bank 6 of the PC-1360 has one vector and no stub. The PC-1360's ROM versions
// 5 and 2 share the CPU ROM, and their banks' vectors and stubs end alike.
// [ROM:pc1360/cpu-1360.rom@1283, 1A04, 1E80; ROM:pc1475/cpu-1475.rom@1380,
// 19D3, 1DFE, 1E80]
constexpr CodeRange kPc1360Ranges[] = {
    {0x1283, 0x12DA}, {0x1A04, 0x1A35}, {0x1E80, 0x1F75}, {0xFF0D, 0xFF0F},
    {0x4000, 0x435D, 0}, {0x4000, 0x418A, 1}, {0x4000, 0x4143, 2}, {0x4000, 0x40CC, 3},
    {0x4000, 0x414E, 4}, {0x4000, 0x4147, 5}, {0x4000, 0x4003, 6}, {0x4000, 0x4061, 7}};
constexpr CodeRange kPc1475Ranges[] = {
    {0x1380, 0x13D9}, {0x19D3, 0x19E2}, {0x1DFE, 0x1E6E}, {0x1E80, 0x1FDE}, {0xFD7D, 0xFD7F},
    {0x4000, 0x434C, 0}, {0x4000, 0x4212, 1}, {0x4000, 0x418C, 2}, {0x4000, 0x40FA, 3},
    {0x4000, 0x4196, 4}, {0x4000, 0x4245, 5}, {0x4000, 0x41D4, 6}, {0x4000, 0x4123, 7}};

} // namespace

// The PC-140x's, the PC-1261's and the PC-1475's 5 x 7, the PC-1360's and the PC-1350's 5 x 8
// with the blank column their ROMs add.
constexpr FontSpec kPc140xFont{5, 7, 0, kPc140xSources};
constexpr FontSpec kPc1360Font{6, 8, Sc61860Lcd::kDotGlassTextLeft, kPc1360Sources};
constexpr FontSpec kPc1350Font{6, 8, Sc61860Lcd::kDotGlassTextLeft, kPc1350Sources};
constexpr FontSpec kPc1261Font{5, 7, 0, kPc1261Sources};
constexpr FontSpec kPc1475Font{5, 7, 0, kPc1475Sources};

constexpr std::span<const CharKey> kPc1360CharKeys = kPc1360Chars;
constexpr std::span<const CharKey> kPc1421CharKeys = kPc1421Chars;
constexpr std::span<const CharKey> kPc1261CharKeys = kPc1261Chars;

constexpr std::span<const CodeRange> kPc1403FarCalls = kPc1403Ranges;
constexpr std::span<const CodeRange> kPc1460FarCalls = kPc1460Ranges;
constexpr std::span<const CodeRange> kPc1360FarCalls = kPc1360Ranges;
constexpr std::span<const CodeRange> kPc1475FarCalls = kPc1475Ranges;

} // namespace c1403
