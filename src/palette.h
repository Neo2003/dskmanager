#pragma once
#include <QColor>
#include <QString>

// ---------------------------------------------------------------------------
// Amstrad CPC colour palettes
//
// 1) Classic CPC / Gate Array: 27 base colours.
//    - "canonicalHex" = official 0/0x80/0xFF values (CPCWiki)
//    - measured RGB ASIC values come from the PicoGX "CPC Plus colors" table
//      (https://neo2003.github.io/PicoGX/ColorTable.html) with INKR code.
//      These are the exact colours used for the 27 base swatches / rendering.
//
// 2) CPC Plus / ASIC: 4096 colours (12-bit, 4 bits per R/G/B component).
//    Register word (little-endian) = 0x0GRB:
//      bits 11..8 = G, bits 7..4 = R, bits 3..0 = B
//    Memory bytes: low byte = R(7..4) | B(3..0), high byte = G(3..0).
//    Sources: Arnold V Specification (Amstrad 1990), Caprice32 asic.c,
//    CPCWiki ASIC page, roudoudou/Quasar documentation.
//    4-bit component n (0..15) is displayed as 8-bit n * 17 (0x00..0xFF).
//
// Legacy Gate Array colour written on a CPC Plus is mirrored by the ASIC as
// nibble values 0 / 6 / 15 for 0% / 50% / 100% (cpctech "Extra CPC Plus
// Hardware Information" table).
// ---------------------------------------------------------------------------

namespace CpcColours {

struct Info {
    const char *name;
    const char *canonicalHex; // official CPC value (#000000 .. #FFFFFF)
    const char *asicHex;      // PicoGX measured RGB ASIC value
    const char *inkr;         // Gate Array INKR colour code
    int r, g, b;              // measured RGB ASIC (0..255)
};

inline const Info &info(int basic)
{
    static const Info kInfo[27] = {
        { "Black",          "#000000", "#020702", "#54", 0x02, 0x07, 0x02 },
        { "Blue",           "#000080", "#050663", "#44", 0x05, 0x06, 0x63 },
        { "Bright Blue",    "#0000FF", "#0507F1", "#55", 0x05, 0x07, 0xF1 },
        { "Red",            "#800000", "#670600", "#5C", 0x67, 0x06, 0x00 },
        { "Magenta",        "#800080", "#680764", "#58", 0x68, 0x07, 0x64 },
        { "Mauve",          "#8000FF", "#6807F1", "#5D", 0x68, 0x07, 0xF1 },
        { "Bright Red",     "#FF0000", "#FD0704", "#4C", 0xFD, 0x07, 0x04 },
        { "Purple",         "#FF0080", "#FF0764", "#45", 0xFF, 0x07, 0x64 },
        { "Bright Magenta", "#FF00FF", "#FD07F2", "#4D", 0xFD, 0x07, 0xF2 },
        { "Green",          "#008000", "#046703", "#56", 0x04, 0x67, 0x03 },
        { "Cyan",           "#008080", "#046764", "#46", 0x04, 0x67, 0x64 },
        { "Sky Blue",       "#0080FF", "#0567F1", "#57", 0x05, 0x67, 0xF1 },
        { "Yellow",         "#808000", "#686704", "#5E", 0x68, 0x67, 0x04 },
        { "White",          "#808080", "#686764", "#40", 0x68, 0x67, 0x64 },
        { "Pastel Blue",    "#8080FF", "#6867F1", "#5F", 0x68, 0x67, 0xF1 },
        { "Orange",         "#FF8000", "#FD6704", "#4E", 0xFD, 0x67, 0x04 },
        { "Pink",           "#FF8080", "#FD6763", "#47", 0xFD, 0x67, 0x63 },
        { "Pastel Magenta", "#FF80FF", "#FD67F1", "#4F", 0xFD, 0x67, 0xF1 },
        { "Bright Green",   "#00FF00", "#04F502", "#52", 0x04, 0xF5, 0x02 },
        { "Sea Green",      "#00FF80", "#04F562", "#42", 0x04, 0xF5, 0x62 },
        { "Bright Cyan",    "#00FFFF", "#04F5F1", "#53", 0x04, 0xF5, 0xF1 },
        { "Lime",           "#80FF00", "#68F500", "#5A", 0x68, 0xF5, 0x00 },
        { "Pastel Green",   "#80FF80", "#68F564", "#59", 0x68, 0xF5, 0x64 },
        { "Pastel Cyan",    "#80FFFF", "#68F5F1", "#5B", 0x68, 0xF5, 0xF1 },
        { "Bright Yellow",  "#FFFF00", "#FEF504", "#4A", 0xFE, 0xF5, 0x04 },
        { "Pastel Yellow",  "#FFFF80", "#FDF563", "#43", 0xFD, 0xF5, 0x63 },
        { "Bright White",   "#FFFFFF", "#FDF5F0", "#4B", 0xFD, 0xF5, 0xF0 },
    };
    if (basic < 0 || basic >= 27) basic = 0;
    return kInfo[basic];
}

inline QColor color(int basic)
{
    const Info &i = info(basic);
    return QColor(i.r, i.g, i.b);
}

inline const char *name(int basic) { return info(basic).name; }

// Legacy CPC colour (0/50/100%) -> ASIC nibble (0/6/15)
inline int canonicalToPlusNibble(int basic, int channel)
{
    // canonicalHex in info() is always RRGGBB; read it back
    const char *h = info(basic).canonicalHex; // "#RRGGBB"
    int start = 1 + channel * 2;
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return 0;
    };
    int v = hex(h[start]) * 16 + hex(h[start + 1]);
    if (v <= 0x20) return 0;
    if (v <= 0xA0) return 6;
    return 15;
}

inline int makePlus12(int r4, int g4, int b4)
{
    return ((g4 & 0xF) << 8) | ((r4 & 0xF) << 4) | (b4 & 0xF);
}

inline int plusR(int code) { return (code >> 4) & 0xF; }
inline int plusG(int code) { return (code >> 8) & 0xF; }
inline int plusB(int code) { return code & 0xF; }

inline int cpcToPlus12(int basic)
{
    return makePlus12(canonicalToPlusNibble(basic, 0),
                      canonicalToPlusNibble(basic, 1),
                      canonicalToPlusNibble(basic, 2));
}

inline QColor plusToColor(int code)
{
    return QColor(plusR(code) * 17, plusG(code) * 17, plusB(code) * 17);
}

inline QString plusCodeString(int code)
{
    return QString("0x") + QString("%1").arg(code & 0xFFF, 4, 16, QChar('0')).toUpper();
}

} // namespace CpcColours

struct PenColour {
    bool isPlus = false;
    int cpc = 0;     // BASIC colour number 0..26 when isPlus == false
    int plus12 = 0;  // 0x0GRB when isPlus == true

    static PenColour fromCpc(int index)
    {
        PenColour p;
        p.isPlus = false;
        p.cpc = (index < 0 || index >= 27) ? 0 : index;
        return p;
    }

    static PenColour fromPlus(int code)
    {
        PenColour p;
        p.isPlus = true;
        p.plus12 = code & 0xFFF;
        return p;
    }

    QColor toQColor() const
    {
        if (isPlus) return CpcColours::plusToColor(plus12);
        return CpcColours::color(cpc);
    }

    QString describe() const
    {
        if (isPlus) {
            const QColor c = toQColor();
            return QString("CPC Plus %1 (R=%2 V=%3 B=%4) - RGB %5,%6,%7")
                .arg(CpcColours::plusCodeString(plus12))
                .arg(CpcColours::plusR(plus12)).arg(CpcColours::plusG(plus12)).arg(CpcColours::plusB(plus12))
                .arg(c.red()).arg(c.green()).arg(c.blue());
        }
        const CpcColours::Info &i = CpcColours::info(cpc);
        return QString("CPC n°%1 %2 - INKR %3 - canonique %4 - RGB ASIC %5")
            .arg(cpc).arg(i.name).arg(i.inkr).arg(i.canonicalHex).arg(i.asicHex);
    }
};
