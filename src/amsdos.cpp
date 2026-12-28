#include "amsdos.h"
#include <QtGlobal>
#include <QFileInfo>
#include <cstring>

static uint16_t readLE16(const unsigned char *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t readLE24(const unsigned char *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16); }
static void writeLE16(unsigned char *p, uint16_t v) { p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; }
static void writeLE24(unsigned char *p, uint32_t v) { p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; p[2] = (v >> 16) & 0xFF; }

uint16_t Amsdos::checksum(const QByteArray &header128) {
    if (header128.size() < 67) return 0;
    uint16_t sum = 0;
    const unsigned char *p = reinterpret_cast<const unsigned char*>(header128.constData());
    for (int i = 0; i < 67; ++i) sum += p[i];
    return sum;
}

bool Amsdos::isValid(const QByteArray &header128) {
    if (header128.size() < 128) return false;
    const unsigned char *p = reinterpret_cast<const unsigned char*>(header128.constData());
    uint16_t sum = checksum(header128);
    uint16_t stored = readLE16(p + 67);
    if (sum != stored) return false;
    // basic sanity: user 0-15 or 0xE5? usually 0
    if (p[0] > 15 && p[0] != 0xE5) return false;
    // type 0,1,2
    // some files have odd types but valid checksum; accept if checksum matches
    return true;
}

bool Amsdos::looksLikeHeader(const QByteArray &header128) {
    if (header128.size() < 128) return false;
    if (isValid(header128)) return true;
    const unsigned char *p = reinterpret_cast<const unsigned char*>(header128.constData());
    if (p[0] > 15) return false;
    for (int i = 1; i <= 11; i++) {
        unsigned char c = p[i] & 0x7F;
        if (c < 0x20 || c > 0x7E) return false;
    }
    if (p[18] > 2) return false;
    uint16_t load = (uint16_t)(p[21] | (p[22] << 8));
    if (load < 0x100 || load > 0xBFFF) return false;
    return true;
}

AmsdosHeader Amsdos::parse(const QByteArray &header128) {
    AmsdosHeader h;
    if (header128.size() < 128) return h;
    const unsigned char *p = reinterpret_cast<const unsigned char*>(header128.constData());
    h.valid = isValid(header128);
    h.user = p[0];
    std::memcpy(h.name, p + 1, 8);
    std::memcpy(h.ext, p + 9, 3);
    h.type = p[18];
    h.dataLength = readLE16(p + 64);
    h.loadAddress = readLE16(p + 21);
    h.logicalLength = readLE16(p + 24); // sometimes logical length
    h.entryAddress = readLE16(p + 26);
    h.realLength = readLE24(p + 64); // documented as file length in bytes (24-bit) at 64? varies; keep also
    // Standard AMSDOS: 64-65 length, 66 length high? Actually:
    // 0x40 (64): file length low, 0x41 high, 0x42 high byte => 24-bit length
    // 0x43 (67): checksum
    h.realLength = readLE24(p + 64);
    // logicalLength field at 24-25 is "logical length" for basic; for binary often same as load? We'll keep.
    h.logicalLength = readLE16(p + 24);
    return h;
}

QString Amsdos::formatName(const AmsdosHeader &h) {
    QString n = QString::fromLatin1(h.name, 8).trimmed();
    QString e = QString::fromLatin1(h.ext, 3).trimmed();
    // strip high bits
    auto clean = [](QString s){
        for (int i=0;i<s.size();++i){ unsigned char c = (unsigned char)s[i].toLatin1() & 0x7F; if (c < 32) c=' '; s[i]=QChar(c); }
        return s.trimmed();
    };
    n = clean(n); e = clean(e);
    if (e.isEmpty()) return n;
    return n + "." + e;
}

QString Amsdos::normalizeFileName(const QString &input) {
    QString base = QFileInfo(input).fileName().toUpper();
    // remove invalid chars
    QString namePart, extPart;
    int dot = base.lastIndexOf('.');
    if (dot >= 0) { namePart = base.left(dot); extPart = base.mid(dot+1); }
    else { namePart = base; extPart = ""; }
    auto filt = [](const QString &s){
        QString r;
        for (QChar c: s) {
            char ch = c.toLatin1();
            if ((ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='_'||ch=='-' ) r.append(QChar(ch));
        }
        return r;
    };
    namePart = filt(namePart).left(8);
    extPart = filt(extPart).left(3);
    while (namePart.size() < 8) namePart.append(' ');
    while (extPart.size() < 3) extPart.append(' ');
    return namePart + "." + extPart;
}

QByteArray Amsdos::make(const QString &amsName, uint8_t type, uint16_t load, uint16_t entry, uint32_t realLength) {
    QByteArray h(128, '\0');
    unsigned char *p = reinterpret_cast<unsigned char*>(h.data());
    p[0] = 0; // user
    QString up = amsName.toUpper();
    int dot = up.indexOf('.');
    QString n = (dot>=0?up.left(dot):up).left(8);
    QString e = (dot>=0?up.mid(dot+1):QString()).left(3);
    for (int i=0;i<8;i++) p[1+i] = i < n.size() ? (unsigned char)n[i].toLatin1() : ' ';
    for (int i=0;i<3;i++) p[9+i] = i < e.size() ? (unsigned char)e[i].toLatin1() : ' ';
    p[18] = type;
    // 21-22 load, 23-24 ? (sometimes first block), 24-25 logical length, 26-27 entry
    writeLE16(p + 21, load);
    writeLE16(p + 23, load); // copy
    writeLE16(p + 24, (uint16_t)(realLength & 0xFFFF)); // logical length / often not critical
    writeLE16(p + 26, entry);
    // 64-66 real length (24-bit)
    writeLE24(p + 64, realLength & 0xFFFFFF);
    uint16_t sum = 0;
    for (int i=0;i<67;i++) sum += p[i];
    writeLE16(p + 67, sum);
    return h;
}

QByteArray Amsdos::cleanHeader(const QByteArray &header128) {
    if (header128.size() < 128) return header128;
    QByteArray out = header128;
    // zero unused area except meaningful fields; keep 0..68? standard says 69-127 unused
    for (int i = 69; i < 128 && i < out.size(); ++i) out[i] = '\0';
    // recompute checksum just in case? no, keep original meaningful bytes; but zeroing shouldn't affect checksum.
    return out;
}
