#include "z80.h"

namespace {

const char *reg8n[8]  = {"B", "C", "D", "E", "H", "L", "(HL)", "A"};
const char *rpn[4]    = {"BC", "DE", "HL", "SP"};
const char *rp2n[4]   = {"BC", "DE", "HL", "AF"};
const char *ccn[8]    = {"NZ", "Z", "NC", "C", "PO", "PE", "P", "M"};
const char *alun[8]   = {"ADD A", "ADC A", "SUB", "SBC A", "AND", "XOR", "OR", "CP"};
const char *rotn[8]   = {"RLC", "RRC", "RL", "RR", "SLA", "SRA", "SLL", "SRL"};

inline quint8 u8(const QByteArray &d, int i) { return i < d.size() ? (quint8)d[i] : 0; }
inline quint16 u16(const QByteArray &d, int i) { return (quint16)(u8(d, i) | (u8(d, i + 1) << 8)); }
inline QString h2(int v) { return QString("%1").arg(v & 0xFF, 2, 16, QChar('0')).toUpper(); }
inline QString h4(int v) { return QString("%1").arg(v & 0xFFFF, 4, 16, QChar('0')).toUpper(); }

QString decodeCB(const QByteArray &d, int off)
{
    quint8 op = u8(d, off + 1);
    int x = op >> 6, y = (op >> 3) & 7, z = op & 7;
    QString r = reg8n[z];
    switch (x) {
    case 0: return QString("%1 %2").arg(rotn[y], r);
    case 1: return QString("BIT %1,%2").arg(y).arg(r);
    case 2: return QString("RES %1,%2").arg(y).arg(r);
    default: return QString("SET %1,%2").arg(y).arg(r);
    }
}

QString decodeED(const QByteArray &d, int off)
{
    quint8 op = u8(d, off + 1);
    int x = op >> 6, y = (op >> 3) & 7, z = op & 7;
    if (x == 1) {
        switch (z) {
        case 0: return y == 6 ? "IN (C)" : QString("IN %1,(C)").arg(reg8n[y]);
        case 1: return y == 6 ? "OUT (C),0" : QString("OUT (C),%1").arg(reg8n[y]);
        case 2:
            if (y == 6) return QString("SBC HL,%1").arg(rpn[(op >> 4) & 3]);
            return QString("SBC HL,%1").arg(rpn[y >> 1]);
        case 3: {
            int rp = (op >> 4) & 3;
            return QString("LD (%1),%2").arg(h4(u16(d, off + 2)), rpn[rp]);
        }
        case 4: return "NEG";
        case 5: return "RETN";
        case 6: return QString("IM %1").arg(1);
        case 7:
            switch (y) {
            case 0: return "LD I,A";
            case 1: return "LD R,A";
            case 2: return "LD A,I";
            case 3: return "LD A,R";
            case 4: return "RRD";
            case 5: return "RLD";
            default: return "NOP";
            }
        }
    }
    if (x == 2 && y >= 4 && z <= 3) {
        static const char *blk[4][4] = {
            {"LDI", "CPI", "INI", "OUTI"},
            {"LDD", "CPD", "IND", "OUTD"},
            {"LDIR", "CPIR", "INIR", "OTIR"},
            {"LDDR", "CPDR", "INDR", "OTDR"},
        };
        return blk[y - 4][z];
    }
    // fallback table for common ED ops
    switch (op) {
    case 0x40: return "IN B,(C)";
    case 0x41: return "OUT (C),B";
    case 0x42: return "SBC HL,BC";
    case 0x43: return QString("LD (%1),BC").arg(h4(u16(d, off + 2)));
    case 0x44: return "NEG";
    case 0x45: return "RETN";
    case 0x46: return "IM 0";
    case 0x47: return "LD I,A";
    case 0x4A: return "ADC HL,BC";
    case 0x4B: return QString("LD BC,(%1)").arg(h4(u16(d, off + 2)));
    case 0x4D: return "RETI";
    case 0x4F: return "LD R,A";
    case 0x52: return "SBC HL,DE";
    case 0x53: return QString("LD (%1),DE").arg(h4(u16(d, off + 2)));
    case 0x56: return "IM 1";
    case 0x57: return "LD A,I";
    case 0x5A: return "ADC HL,DE";
    case 0x5B: return QString("LD DE,(%1)").arg(h4(u16(d, off + 2)));
    case 0x5E: return "IM 2";
    case 0x5F: return "LD A,R";
    case 0x62: return "SBC HL,HL";
    case 0x63: return QString("LD (%1),HL").arg(h4(u16(d, off + 2)));
    case 0x67: return "RRD";
    case 0x6A: return "ADC HL,HL";
    case 0x6B: return QString("LD HL,(%1)").arg(h4(u16(d, off + 2)));
    case 0x6F: return "RLD";
    case 0x72: return "SBC HL,SP";
    case 0x73: return QString("LD (%1),SP").arg(h4(u16(d, off + 2)));
    case 0x7A: return "ADC HL,SP";
    case 0x7B: return QString("LD SP,(%1)").arg(h4(u16(d, off + 2)));
    }
    return QString("ED %1").arg(h2(op));
}

} // namespace

namespace Z80 {

Z80Insn disassemble(const QByteArray &data, int offset, quint16 address)
{
    Z80Insn r;
    quint8 op = u8(data, offset);
    int nn = u16(data, offset + 1);
    int e = (qint8)u8(data, offset + 1);
    int target = (address + 2 + e) & 0xFFFF;

    if (op == 0xCB) { r.len = 2; r.text = decodeCB(data, offset); return r; }
    if (op == 0xED) { r.len = 2; r.text = decodeED(data, offset); return r; }
    if (op == 0xDD || op == 0xFD) {
        QString ix = op == 0xDD ? "IX" : "IY";
        quint8 op2 = u8(data, offset + 1);
        if (op2 == 0xCB) {
            int dd = (qint8)u8(data, offset + 2);
            quint8 op3 = u8(data, offset + 3);
            int x = op3 >> 6, y = (op3 >> 3) & 7, z = op3 & 7;
            QString mem = QString("(%1%2%3)").arg(ix).arg(dd < 0 ? "-" : "+").arg(qAbs(dd));
            r.len = 4;
            if (x == 0) r.text = QString("%1 %2").arg(rotn[y], mem);
            else if (x == 1) r.text = QString("BIT %1,%2").arg(y).arg(mem);
            else if (x == 2) r.text = QString("RES %1,%2").arg(y).arg(mem);
            else r.text = QString("SET %1,%2").arg(y).arg(mem);
            if (z != 6 && x != 1) r.text += QString(" (%1)").arg(reg8n[z]);
            return r;
        }
        // decode the rest as if plain, then substitute
        Z80Insn inner = disassemble(data, offset + 1, address + 1);
        QString t = inner.text;
        r.len = 1 + inner.len;
        if (t.contains("(HL)")) {
            int dd = (qint8)u8(data, offset + 2);
            QString mem = QString("(%1%2%3)").arg(ix).arg(dd < 0 ? "-" : "+").arg(qAbs(dd));
            if (t.contains(",n") && inner.len == 2) {
                t.replace("(HL)", mem);
                t.replace(",n", "," + h2(u8(data, offset + 3)));
                r.len = 4;
            } else {
                t.replace("(HL)", mem);
                r.len = 3;
            }
        } else if (t.contains("HL")) {
            t.replace("HL", ix);
        } else if (t.startsWith("LD ") && t.contains(",n")) {
            // e.g. LD BC,nn -> unchanged, but IX variants exist for 0x21
        }
        if (op2 == 0x21) { t = QString("LD %1,%2").arg(ix, h4(nn)); r.len = 3; }
        if (op2 == 0x22) { t = QString("LD (%1),%2").arg(h4(nn), ix); r.len = 3; }
        if (op2 == 0x2A) { t = QString("LD %1,(%2)").arg(ix, h4(nn)); r.len = 3; }
        r.text = t;
        return r;
    }

    static QString mainS[256];
    static bool built = false;
    if (!built) {
        built = true;
        for (int i = 0; i < 256; i++) mainS[i] = QString("DB %1").arg(h2(i));
        // LD r,r'
        for (int i = 0x40; i <= 0x7F; i++) {
            if (i == 0x76) { mainS[i] = "HALT"; continue; }
            mainS[i] = QString("LD %1,%2").arg(reg8n[(i >> 3) & 7], reg8n[i & 7]);
        }
        for (int i = 0x80; i <= 0xBF; i++) mainS[i] = QString("%1 %2").arg(alun[(i >> 3) & 7], reg8n[i & 7]);
        // groups
        for (int i = 0; i < 4; i++) {
            mainS[0x01 + 0x10 * i] = QString("LD %1,nn").arg(rpn[i]);
            mainS[0x02 + 0x10 * i] = QString("LD (%1),A").arg(i == 3 ? "nn" : rpn[i]);
            mainS[0x03 + 0x10 * i] = QString("INC %1").arg(rpn[i]);
            mainS[0x09 + 0x10 * i] = QString("ADD HL,%1").arg(rpn[i]);
            mainS[0x0A + 0x10 * i] = QString("LD A,(%1)").arg(i == 3 ? "nn" : rpn[i]);
            mainS[0x0B + 0x10 * i] = QString("DEC %1").arg(rpn[i]);
        }
        for (int i = 0; i < 8; i++) {
            mainS[0x04 + i * 8] = QString("INC %1").arg(reg8n[i]);
            mainS[0x05 + i * 8] = QString("DEC %1").arg(reg8n[i]);
            mainS[0x06 + i * 8] = QString("LD %1,n").arg(reg8n[i]);
        }
        mainS[0x00] = "NOP"; mainS[0x07] = "RLCA"; mainS[0x0F] = "RRCA";
        mainS[0x08] = "EX AF,AF'"; mainS[0x10] = "DJNZ e"; mainS[0x17] = "RLA";
        mainS[0x18] = "JR e"; mainS[0x1F] = "RRA"; mainS[0x20] = "JR NZ,e";
        mainS[0x27] = "DAA"; mainS[0x28] = "JR Z,e"; mainS[0x2F] = "CPL";
        mainS[0x30] = "JR NC,e"; mainS[0x37] = "SCF"; mainS[0x38] = "JR C,e"; mainS[0x3F] = "CCF";
        mainS[0x22] = "LD (nn),HL"; mainS[0x2A] = "LD HL,(nn)";
        mainS[0x32] = "LD (nn),A"; mainS[0x3A] = "LD A,(nn)";
        mainS[0x76] = "HALT";
        const int rst[8] = {0x00, 0x08, 0x10, 0x18, 0x20, 0x28, 0x30, 0x38};
        for (int i = 0; i < 8; i++) {
            int base = 0xC7 + i * 8;
            mainS[base] = QString("RST %1").arg(h2(rst[i]));
        }
        for (int i = 0; i < 4; i++) {
            mainS[0xC1 + i * 0x10] = QString("POP %1").arg(rp2n[i]);
            mainS[0xC5 + i * 0x10] = QString("PUSH %1").arg(rp2n[i]);
        }
        mainS[0xC0] = "RET NZ"; mainS[0xC8] = "RET Z"; mainS[0xD0] = "RET NC"; mainS[0xD8] = "RET C";
        mainS[0xE0] = "RET PO"; mainS[0xE8] = "RET PE"; mainS[0xF0] = "RET P"; mainS[0xF8] = "RET M";
        mainS[0xC9] = "RET"; mainS[0xD9] = "EXX"; mainS[0xE9] = "JP (HL)"; mainS[0xF9] = "LD SP,HL";
        mainS[0xC2] = "JP NZ,nn"; mainS[0xCA] = "JP Z,nn"; mainS[0xD2] = "JP NC,nn"; mainS[0xDA] = "JP C,nn";
        mainS[0xE2] = "JP PO,nn"; mainS[0xEA] = "JP PE,nn"; mainS[0xF2] = "JP P,nn"; mainS[0xFA] = "JP M,nn";
        mainS[0xC3] = "JP nn"; mainS[0xE3] = "EX (SP),HL"; mainS[0xEB] = "EX DE,HL"; mainS[0xFB] = "EI";
        mainS[0xC4] = "CALL NZ,nn"; mainS[0xCC] = "CALL Z,nn"; mainS[0xD4] = "CALL NC,nn"; mainS[0xDC] = "CALL C,nn";
        mainS[0xE4] = "CALL PO,nn"; mainS[0xEC] = "CALL PE,nn"; mainS[0xF4] = "CALL P,nn"; mainS[0xFC] = "CALL M,nn";
        mainS[0xCD] = "CALL nn"; mainS[0xF3] = "DI";
        mainS[0xD3] = "OUT (n),A"; mainS[0xDB] = "IN A,(n)";
        mainS[0xC6] = "ADD A,n"; mainS[0xCE] = "ADC A,n"; mainS[0xD6] = "SUB n"; mainS[0xDE] = "SBC A,n";
        mainS[0xE6] = "AND n"; mainS[0xEE] = "XOR n"; mainS[0xF6] = "OR n"; mainS[0xFE] = "CP n";
    }

    QString t = mainS[op];
    r.len = 1;
    if (t.endsWith(",nn") || t.endsWith(" nn")) {
        r.len = 3;
        t.replace("nn", h4(nn));
    } else if (t.endsWith(",n") || t.endsWith(" n")) {
        r.len = 2;
        t.replace("n", h2(u8(data, offset + 1)));
    } else if (t.endsWith(",e") || t.endsWith(" e")) {
        r.len = 2;
        t.replace("e", h4(target));
    }
    r.text = t;
    return r;
}

QString format(const QByteArray &data, int offset, quint16 address, int maxBytes)
{
    Z80Insn ins = disassemble(data, offset, address);
    QString bytes;
    for (int i = 0; i < ins.len; i++) bytes += h2(u8(data, offset + i)) + (i + 1 < ins.len ? " " : "");
    Q_UNUSED(maxBytes);
    return QString("%1 %2   %3").arg(h4(address), bytes.leftJustified(8), ins.text);
}

} // namespace Z80
