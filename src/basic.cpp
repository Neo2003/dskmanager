#include "basic.h"
#include <QStringList>
#include <cmath>

namespace {

// Locomotive BASIC keyword tokens, 0x80..0xFE (extracted from ManageDsk.exe / CPC ROM).
const char *kKeywords[127] = {
    "AFTER", "AUTO", "BORDER", "CALL", "CAT", "CHAIN", "CLEAR", "CLG",
    "CLOSEIN", "CLOSEOUT", "CLS", "CONT", "DATA", "DEF", "DEFINT", "DEFREAL",
    "DEFSTR", "DEG", "DELETE", "DIM", "DRAW", "DRAWR", "EDIT", "ELSE",
    "END", "ENT", "ENV", "ERASE", "ERROR", "EVERY", "FOR", "GOSUB",
    "GOTO", "IF", "INK", "INPUT", "KEY", "LET", "LINE", "LIST",
    "LOAD", "LOCATE", "MEMORY", "MERGE", "MID$", "MODE", "MOVE", "MOVER",
    "NEXT", "NEW", "ON", "ON BREAK", "ON ERROR GOTO", "SQ", "OPENIN", "OPENOUT",
    "ORIGIN", "OUT", "PAPER", "PEN", "PLOT", "PLOTR", "POKE", "PRINT",
    "'", "RAD", "RANDOMIZE", "READ", "RELEASE", "REM", "RENUM", "RESTORE",
    "RESUME", "RETURN", "RUN", "SAVE", "SOUND", "SPEED", "STOP", "SYMBOL",
    "TAG", "TAGOFF", "TROFF", "TRON", "WAIT", "WEND", "WHILE", "WIDTH",
    "WINDOW", "WRITE", "ZONE", "DI", "EI", "FILL", "GRAPHICS", "MASK",
    "FRAME", "CURSOR", nullptr, "ERL", "FN", "SPC", "STEP", "SWAP",
    nullptr, nullptr, "TAB", "THEN", "TO", "USING", ">", "=",
    ">=", "<", "<>", "<=", "+", "-", "*", "/",
    "^", "\\", "AND", "MOD", "OR", "XOR", "NOT",
};

// 0xFF extended function tokens (code -> name).
struct FuncEntry { int code; const char *name; };
const FuncEntry kFunctions[] = {
    {0x00,"ABS"},{0x01,"ASC"},{0x02,"ATN"},{0x03,"CHR$"},{0x04,"CINT"},
    {0x05,"COS"},{0x06,"CREAL"},{0x07,"EXP"},{0x08,"FIX"},{0x09,"FRE"},
    {0x0A,"INKEY"},{0x0B,"INP"},{0x0C,"INT"},{0x0D,"JOY"},{0x0E,"LEN"},
    {0x0F,"LOG"},{0x10,"LOG10"},{0x11,"LOWER$"},{0x12,"PEEK"},{0x13,"REMAIN"},
    {0x14,"SGN"},{0x15,"SIN"},{0x16,"SPACE$"},{0x17,"SQ"},{0x18,"SQR"},
    {0x19,"STR$"},{0x1A,"TAN"},{0x1B,"UNT"},{0x1C,"UPPER$"},{0x1D,"VAL"},
    {0x40,"EOF"},{0x41,"ERR"},{0x42,"HIMEM"},{0x43,"INKEY$"},{0x44,"PI"},
    {0x45,"RND"},{0x46,"TIME"},{0x47,"XPOS"},{0x48,"YPOS"},{0x49,"DERR"},
    {0x71,"BIN$"},{0x72,"DEC$"},{0x73,"HEX$"},{0x74,"INSTR"},{0x75,"LEFT$"},
    {0x76,"MAX"},{0x77,"MIN"},{0x78,"POS"},{0x79,"RIGHT$"},{0x7A,"ROUND"},
    {0x7B,"STRING$"},{0x7C,"TEST"},{0x7D,"TESTR"},{0x7E,"COPYCHR$"},{0x7F,"VPOS"},
};

QString functionName(int code)
{
    for (const auto &f : kFunctions)
        if (f.code == code) return QString::fromLatin1(f.name);
    return QString();
}

QString formatFloat(double v)
{
    if (std::fabs(v - std::round(v)) < 1e-9 && std::fabs(v) < 1e12)
        return QString::number((qint64)std::round(v));
    QString s = QString::number(v, 'f', 6);
    while (s.endsWith('0')) s.chop(1);
    if (s.endsWith('.')) s.chop(1);
    return s;
}

} // namespace

namespace Basic {

QString keywordForToken(int token)
{
    if (token < 0x80 || token > 0xFE) return QString();
    const char *t = kKeywords[token - 0x80];
    return t ? QString::fromLatin1(t) : QString();
}

QString listing(const QByteArray &program, bool wrap80)
{
    QStringList lines;
    const int n = program.size();
    const unsigned char *p = reinterpret_cast<const unsigned char*>(program.constData());
    int pos = 0;

    while (pos + 4 <= n) {
        int recLen = p[pos] | (p[pos + 1] << 8);
        int lineNo = p[pos + 2] | (p[pos + 3] << 8);
        if (recLen < 4 || pos + recLen > n || lineNo == 0 || lineNo > 65535)
            break;
        int end = pos + recLen;
        int i = pos + 4;
        QString out = QString::number(lineNo) + " ";
        while (i < end) {
            unsigned char b = p[i++];
            if (b == 0x00) break;
            if (b == 0x01) { out += ":"; continue; }
            if (b == 0x02 || b == 0x03 || (b >= 0x0A && b <= 0x0D)) {
                // variable token: [tok][2 bytes][name chars, last has bit7 set]
                if (b == 0x03) i += 2;       // string variable
                else if (b == 0x0A) i += 2;  // numeric variable
                else if (b == 0x0B) i += 2;
                else if (b == 0x0C) i += 2;
                else if (b == 0x0D) i += 2;
                else i += 2;
                while (i < end) {
                    unsigned char c = p[i++];
                    out += QChar(c & 0x7F);
                    if (c & 0x80) break;
                }
                if (b == 0x03) out += "$";
                else if (b == 0x02) out += "%";
                continue;
            }
            if (b == 0x18) { out += "10"; continue; }
            if (b >= 0x0E && b <= 0x17) { out += QChar('0' + (b - 0x0E)); continue; }
            if (b == 0x19) {
                if (i < end) out += QString::number(p[i++]);
                continue;
            }
            if (b == 0x1A || b == 0x1E) {
                if (i + 1 < end) {
                    int v = p[i] | (p[i + 1] << 8);
                    i += 2;
                    out += QString::number(v);
                }
                continue;
            }
            if (b == 0x1C) {
                if (i + 1 < end) {
                    int v = p[i] | (p[i + 1] << 8);
                    i += 2;
                    out += "&" + QString("%1").arg(v, 1, 16, QChar('0')).toUpper();
                }
                continue;
            }
            if (b == 0x1F) {
                if (i + 4 < end) {
                    quint32 mant = (quint32)p[i] | ((quint32)p[i + 1] << 8)
                                 | ((quint32)p[i + 2] << 16) | ((quint32)p[i + 3] << 24);
                    bool neg = (p[i + 3] & 0x80) != 0;
                    mant &= 0x7FFFFFFF;
                    int exp = (int)p[i + 4] - 0x81;
                    double v = (1.0 + (double)mant / 2147483648.0) * std::pow(2.0, exp);
                    if (neg) v = -v;
                    i += 5;
                    out += formatFloat(v);
                }
                continue;
            }
            if (b >= 0x20 && b <= 0x7B) { out += QChar(b); continue; }
            if (b == 0x7C) { out += "|"; continue; }
            if (b == 0xFF) {
                if (i < end) {
                    unsigned char c = p[i++];
                    if (c < 0x80) {
                        QString fn = functionName(c);
                        if (!fn.isEmpty()) out += fn;
                        else out += QString("{FF %1}").arg(c, 2, 16, QChar('0')).toUpper();
                    } else {
                        out += QChar(c & 0x7F);
                    }
                }
                continue;
            }
            if (b >= 0x80 && b <= 0xFE) {
                QString kw = keywordForToken(b);
                if (!kw.isEmpty()) out += kw;
                else out += QString("{%1}").arg(b, 2, 16, QChar('0')).toUpper();
                if (b == 0xC5 || b == 0xC0) {
                    // REM / ' : the rest of the line is literal text
                    while (i < end) {
                        unsigned char c = p[i++];
                        if (c == 0x00) break;
                        out += QChar(c & 0x7F);
                    }
                    break;
                }
                continue;
            }
            out += QString("{%1}").arg(b, 2, 16, QChar('0')).toUpper();
        }
        lines << out;
        pos = end;
    }

    if (lines.isEmpty())
        return QStringLiteral("(pas un programme BASIC en clair, ou vide)");
    if (!wrap80)
        return lines.join("\n");
    QStringList wrapped;
    for (const QString &l : lines) {
        QString rest = l;
        while (rest.size() > 80) {
            wrapped << rest.left(80);
            rest = "  " + rest.mid(80);
        }
        wrapped << rest;
    }
    return wrapped.join("\n");
}

} // namespace Basic
