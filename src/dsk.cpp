#include "dsk.h"
#include "amsdos.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QtEndian>
#include <algorithm>
#include <cstring>

static QString paddedName(const char *name, int len) {
    QByteArray b(name, len);
    QString s;
    for (int i=0;i<len;i++) {
        unsigned char c = (unsigned char)b[i] & 0x7F;
        if (c < 32 || c == 127) c = ' ';
        s.append(QChar(c));
    }
    return s;
}

static QByteArray toAmsName(const QString &input) {
    // returns "NAME    EXT" as 11 chars no dot, padded
    QString up = input.toUpper().trimmed();
    // if contains path, strip
    up = QFileInfo(up).fileName();
    QString n, e;
    int dot = up.lastIndexOf('.');
    if (dot >= 0) { n = up.left(dot); e = up.mid(dot+1); }
    else { n = up; e = ""; }
    auto filt = [](const QString &s){
        QString r;
        for (QChar c: s) {
            char ch = c.toLatin1();
            if ((ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='_') r.append(QChar(ch));
            else if (ch=='-' ) r.append('-');
        }
        return r;
    };
    n = filt(n).left(8);
    e = filt(e).left(3);
    while (n.size() < 8) n.append(' ');
    while (e.size() < 3) e.append(' ');
    return (n+e).toLatin1();
}

static QString amsToDisplay(const QByteArray &n11) {
    QString n = paddedName(n11.constData(), 8).trimmed();
    QString e = paddedName(n11.constData()+8, 3).trimmed();
    if (e.isEmpty()) return n;
    return n + "." + e;
}

DskSector* Dsk::findSector(DskImage &img, int track, int side, uint8_t sectorId) {
    int idx = track * img.sides + side;
    if (idx < 0 || idx >= img.tracksData.size()) return nullptr;
    for (auto &s : img.tracksData[idx].sectors) {
        if (s.r == sectorId) return &s;
    }
    return nullptr;
}
const DskSector* Dsk::findSectorConst(const DskImage &img, int track, int side, uint8_t sectorId) {
    int idx = track * img.sides + side;
    if (idx < 0 || idx >= img.tracksData.size()) return nullptr;
    for (const auto &s : img.tracksData[idx].sectors) {
        if (s.r == sectorId) return &s;
    }
    return nullptr;
}

static bool readExact(QFile &f, char *dst, qint64 n) { return f.read(dst, n) == n; }

static bool isBigDisk(const DskImage &img) {
    int totalBlocks = (img.tracks * qMax(1, (int)img.sides) * 9 * 512) / 1024;
    return totalBlocks > 255;
}

static QVector<int> entryBlocksOf(const unsigned char *e, bool big) {
    QVector<int> bl;
    if (big) {
        for (int b = 0; b < 8; b++) {
            int v = e[16 + b * 2] | (e[16 + b * 2 + 1] << 8);
            if (v) bl.push_back(v);
        }
    } else {
        for (int b = 0; b < 16; b++) if (e[16 + b]) bl.push_back(e[16 + b]);
    }
    return bl;
}

static void putEntryBlocks(unsigned char *e, bool big, const QVector<int> &blocks) {
    if (big) {
        for (int b = 0; b < 8; b++) {
            int v = b < blocks.size() ? blocks[b] : 0;
            e[16 + b * 2] = v & 0xFF;
            e[16 + b * 2 + 1] = (v >> 8) & 0xFF;
        }
    } else {
        for (int b = 0; b < 16; b++) e[16 + b] = b < blocks.size() ? (unsigned char)blocks[b] : 0;
    }
}

DskImage Dsk::load(const QString &path) {
    DskImage img;
    img.name = path;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { img.lastError = "Cannot open file"; return img; }
    QByteArray header = f.read(256);
    if (header.size() < 256) { img.lastError = "File too small"; return img; }
    QByteArray sig = header.left(34);
    bool ext = sig.startsWith("EXTENDED CPC DSK");
    bool std = sig.startsWith("MV - CPCEMU Disk-File");
    if (!ext && !std) { img.lastError = "Not a DSK file"; return DskImage(); }
    img.extended = ext;
    const unsigned char *hp = reinterpret_cast<const unsigned char*>(header.constData());
    img.tracks = hp[0x30];
    img.sides = hp[0x31];
    uint16_t trackSize = (uint16_t)hp[0x32] | ((uint16_t)hp[0x33] << 8);
    if (img.sides == 0) img.sides = 1;
    if (img.tracks == 0) { img.lastError = "Invalid track count"; return DskImage(); }

    QVector<int> trackSizes;
    if (ext) {
        int count = img.tracks * img.sides;
        QByteArray tbl = header.mid(0x34, count);
        trackSizes.resize(count);
        for (int i=0;i<count;i++) trackSizes[i] = (unsigned char)(i < tbl.size() ? tbl[i] : 0) * 256;
    } else {
        trackSizes.fill(trackSize, img.tracks * img.sides);
    }

    for (int t = 0; t < img.tracks; ++t) {
        for (int s = 0; s < img.sides; ++s) {
            int idx = t * img.sides + s;
            DskTrack trk;
            trk.track = t; trk.side = s;
            int tsz = (idx < trackSizes.size()) ? trackSizes[idx] : 0;
            if (tsz == 0) {
                // unformatted/empty track
                img.tracksData.push_back(trk);
                continue;
            }
            QByteArray th = f.read(256);
            if (th.size() < 256) { img.lastError = "Truncated track header"; img.tracks=0; return img; }
            if (!th.startsWith("Track-Info")) { img.lastError = "Bad track header"; img.tracks=0; return img; }
            const unsigned char *tp = reinterpret_cast<const unsigned char*>(th.constData());
            trk.track = tp[0x10];
            trk.side = tp[0x11];
            trk.sectorSize = 128 << tp[0x14];
            uint8_t secCount = tp[0x15];
            // read sector infos
            struct SI { uint8_t c,h,r,n,st1,st2; uint16_t actual; };
            QVector<SI> sis;
            for (int i=0;i<secCount && (0x18 + i*8 + 8) <= th.size(); i++) {
                const unsigned char *sp = tp + 0x18 + i*8;
                SI si; si.c=sp[0]; si.h=sp[1]; si.r=sp[2]; si.n=sp[3]; si.st1=sp[4]; si.st2=sp[5];
                if (ext) si.actual = (uint16_t)sp[6] | ((uint16_t)sp[7] << 8);
                else si.actual = 128 << si.n;
                sis.push_back(si);
            }
            for (const auto &si : sis) {
                DskSector sec;
                sec.c=si.c; sec.h=si.h; sec.r=si.r; sec.n=si.n;
                sec.fdcStatus1=si.st1; sec.fdcStatus2=si.st2;
                sec.size = si.actual;
                sec.data = f.read(sec.size);
                if (sec.data.size() != sec.size) { img.lastError = "Truncated sector data"; img.tracks=0; return img; }
                trk.sectors.push_back(sec);
            }
            img.tracksData.push_back(trk);
        }
    }
    return img;
}

static void writeLE16(char *p, uint16_t v){ p[0]=char(v&0xFF); p[1]=char((v>>8)&0xFF); }

bool Dsk::save(const DskImage &img, const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    QByteArray header(256, '\0');
    if (img.extended) {
        const char *sig = "EXTENDED CPC DSK File\r\nDisk-Info\r\n";
        memcpy(header.data(), sig, strlen(sig));
    } else {
        const char *sig = "MV - CPCEMU Disk-File\r\nDisk-Info\r\n";
        memcpy(header.data(), sig, strlen(sig));
        const char *creator = "ManageDskQt 0.20";
        memcpy(header.data()+0x22, creator, strlen(creator));
    }
    unsigned char *hp = reinterpret_cast<unsigned char*>(header.data());
    hp[0x30] = img.tracks;
    hp[0x31] = img.sides;
    if (!img.extended) {
        // fixed track size: 256 + 9*512 = 4864 for standard data format
        uint16_t tsz = 0;
        // compute from first non-empty track
        for (const auto &t : img.tracksData) { if (!t.sectors.isEmpty()) { tsz = 256; for (const auto &s: t.sectors) tsz += s.data.size(); break; } }
        if (tsz == 0) tsz = 256 + 9*512;
        writeLE16(header.data()+0x32, tsz);
    } else {
        // track size table
        for (int i=0;i<img.tracksData.size() && (0x34+i) < 256; i++) {
            const auto &t = img.tracksData[i];
            if (t.sectors.isEmpty()) { hp[0x34+i] = 0; continue; }
            int tsz = 256;
            for (const auto &s: t.sectors) tsz += s.data.size();
            hp[0x34+i] = (unsigned char)((tsz + 255) / 256);
        }
    }
    if (f.write(header) != header.size()) return false;

    for (const auto &t : img.tracksData) {
        QByteArray th(256, '\0');
        memcpy(th.data(), "Track-Info\r\n", 12);
        unsigned char *tp = reinterpret_cast<unsigned char*>(th.data());
        tp[0x10] = t.track;
        tp[0x11] = t.side;
        tp[0x14] = 2; // 512
        tp[0x15] = (uint8_t)t.sectors.size();
        tp[0x16] = 0x4E; // gap
        tp[0x17] = 0xE5; // filler
        for (int i=0;i<t.sectors.size() && (0x18 + i*8 + 8) <= 256; i++) {
            const auto &s = t.sectors[i];
            unsigned char *sp = tp + 0x18 + i*8;
            sp[0]=s.c; sp[1]=s.h; sp[2]=s.r; sp[3]=s.n;
            sp[4]=s.fdcStatus1; sp[5]=s.fdcStatus2;
            uint16_t actual = (uint16_t)s.data.size();
            sp[6] = actual & 0xFF; sp[7] = (actual >> 8) & 0xFF;
        }
        if (f.write(th) != th.size()) return false;
        for (const auto &s : t.sectors) {
            if (f.write(s.data) != s.data.size()) return false;
        }
    }
    return true;
}

DskImage Dsk::createBlank(int tracks, int sides, bool extended) {
    DskImage img;
    img.extended = extended;
    img.tracks = (uint8_t)tracks;
    img.sides = (uint8_t)sides;
    for (int t=0;t<tracks;t++) {
        for (int s=0;s<sides;s++) {
            DskTrack trk;
            trk.track = t; trk.side = s; trk.sectorSize = 512;
            for (int sec=0; sec<9; sec++) {
                DskSector dsec;
                dsec.c = t; dsec.h = s; dsec.r = 0xC1 + sec; dsec.n = 2;
                dsec.size = 512;
                dsec.data = QByteArray(512, '\xE5');
                // sector header bytes? no, data is just data
                trk.sectors.push_back(dsec);
            }
            img.tracksData.push_back(trk);
        }
    }
    return img;
}

// A DATA disk is filled sequentially: track 0 side 0 sectors C1..C9,
// then side 1, then track 1, ... A 1 KB block spans 2 consecutive sectors
// and may cross a track (or side) boundary.
static const DskSector *sectorAt(const DskImage &img, int globalSector)
{
    const int spt = 9;
    int sides = qMax(1, (int)img.sides);
    int perCylinder = spt * sides;
    int cylinder = globalSector / perCylinder;
    int rem = globalSector % perCylinder;
    int side = rem / spt;
    int secInTrack = rem % spt;
    int idx = cylinder * sides + side;
    if (idx < 0 || idx >= img.tracksData.size()) return nullptr;
    uint8_t sid = 0xC1 + secInTrack;
    for (const auto &sec : img.tracksData[idx].sectors)
        if (sec.r == sid) return &sec;
    return nullptr;
}

static QByteArray readBlock(const DskImage &img, int block)
{
    QByteArray out;
    for (int i = 0; i < 2; i++) {
        const DskSector *sec = sectorAt(img, block * 2 + i);
        out.append(sec ? sec->data : QByteArray(512, '\xE5'));
    }
    return out.left(1024);
}

static bool writeBlock(DskImage &img, int block, const QByteArray &data)
{
    const int spt = 9;
    int sides = qMax(1, (int)img.sides);
    int perCylinder = spt * sides;
    for (int i = 0; i < 2; i++) {
        int globalSector = block * 2 + i;
        int cylinder = globalSector / perCylinder;
        int rem = globalSector % perCylinder;
        int side = rem / spt;
        int secInTrack = rem % spt;
        int idx = cylinder * sides + side;
        if (idx < 0 || idx >= img.tracksData.size()) return false;
        uint8_t sid = 0xC1 + secInTrack;
        DskSector *found = nullptr;
        for (auto &sec : img.tracksData[idx].sectors)
            if (sec.r == sid) { found = &sec; break; }
        if (!found) continue;
        QByteArray chunk = data.mid(i * 512, 512);
        if (chunk.size() < 512) chunk.append(QByteArray(512 - chunk.size(), '\xE5'));
        found->data = chunk;
        found->size = 512;
    }
    return true;
}

QVector<CatalogEntry> Dsk::catalog(const DskImage &img) {
    QVector<CatalogEntry> entries;
    QByteArray dir;
    for (int b = 0; b < 2; b++) dir.append(readBlock(img, b));
    int entryCount = dir.size() / 32;
    bool big = isBigDisk(img);

    struct Agg { CatalogEntry ce; QMap<int, QVector<int>> extBlocks; int totalRecords = 0; };
    QMap<QString, Agg> map;
    QVector<QString> order;
    for (int i = 0; i < entryCount; i++) {
        const unsigned char *e = reinterpret_cast<const unsigned char*>(dir.constData() + i * 32);
        uint8_t user = e[0];
        if (user == 0xE5 || user > 15) continue;
        QByteArray name11(reinterpret_cast<const char*>(e + 1), 11);
        bool ro = (e[9] & 0x80) != 0;
        bool hidden = (e[10] & 0x80) != 0;
        bool sys = (e[11] & 0x80) != 0;
        QByteArray clean = name11;
        for (int k = 0; k < clean.size(); k++) clean[k] = (char)(clean[k] & 0x7F);
        QString key = QString::number(user) + ":" + QString::fromLatin1(clean);
        int extent = (e[12] & 0x1F) | ((e[14] & 0x3F) << 5);
        if (!map.contains(key)) {
            Agg a;
            a.ce.user = user;
            a.ce.filename = amsToDisplay(clean);
            map[key] = a;
            order.push_back(key);
        }
        Agg &a = map[key];
        a.ce.readOnly = a.ce.readOnly || ro;
        a.ce.hidden = a.ce.hidden || hidden;
        a.ce.system = a.ce.system || sys;
        a.ce.dirIndices.push_back(i);
        a.extBlocks[extent] = entryBlocksOf(e, big);
        a.totalRecords += e[15];
    }

    for (const QString &key : order) {
        Agg &a = map[key];
        CatalogEntry ce = a.ce;
        ce.sizeBytes = (uint32_t)a.totalRecords * 128;
        ce.firstBlock = -1;
        QList<int> keys = a.extBlocks.keys();
        std::sort(keys.begin(), keys.end());
        for (int ext : keys) {
            for (int b : a.extBlocks[ext]) {
                if (ce.firstBlock < 0) ce.firstBlock = b;
            }
        }
        ce.hasAmsdos = false;
        ce.typeName = "RAW";
        if (ce.firstBlock > 0) {
            QByteArray b0 = readBlock(img, ce.firstBlock);
            QByteArray hdr = b0.left(128);
            if (Amsdos::looksLikeHeader(hdr)) {
                ce.hasAmsdos = true;
                AmsdosHeader h = Amsdos::parse(hdr);
                ce.amsdosType = h.type;
                ce.loadAddress = h.loadAddress;
                ce.entryAddress = h.entryAddress;
                ce.amsdosLength = h.realLength;
                if (h.type == 0) ce.typeName = "BASIC";
                else if (h.type == 1) ce.typeName = "BAS.P";
                else if (h.type == 2) ce.typeName = "BINARY";
                else ce.typeName = "AMSDOS";
            } else {
                bool ascii = true;
                int check = qMin((int)ce.sizeBytes, 256);
                QByteArray sample = b0.left(check);
                for (int i = 0; i < sample.size(); i++) {
                    unsigned char c = (unsigned char)sample[i];
                    if (c == 0) { ascii = false; break; }
                }
                ce.typeName = ascii ? "ASCII?" : "BINARY?";
            }
        }
        entries.push_back(ce);
    }
    return entries;
}

QByteArray Dsk::readFileData(const DskImage &img, const CatalogEntry &entry) {
    QVector<int> blocks = blockList(img, entry);
    QByteArray out;
    for (int b : blocks) out.append(readBlock(img, b));
    if (entry.sizeBytes > 0 && (uint32_t)out.size() > entry.sizeBytes) out = out.left(entry.sizeBytes);
    return out;
}

static bool findFreeDirSlot(const QByteArray &dir, int &slot) {
    int count = dir.size()/32;
    for (int i=0;i<count;i++) { if ((unsigned char)dir[i*32] == 0xE5) { slot=i; return true; } }
    return false;
}

static QVector<int> usedBlocks(const QByteArray &dir, bool big) {
    QVector<int> used;
    int count = dir.size()/32;
    for (int i=0;i<count;i++) {
        const unsigned char *e = reinterpret_cast<const unsigned char*>(dir.constData()+i*32);
        if (e[0] == 0xE5 || e[0] > 15) continue;
        used.append(entryBlocksOf(e, big));
    }
    std::sort(used.begin(), used.end());
    return used;
}

bool Dsk::writeFileData(DskImage &img, const QString &amsName, uint8_t user, const QByteArray &data) {
    QByteArray dir;
    for (int b=0; b<2; b++) dir.append(readBlock(img, b));
    bool big = isBigDisk(img);
    QVector<int> used = usedBlocks(dir, big);
    int totalBlocks = (img.tracks * qMax(1,(int)img.sides) * (Dsk::sectorsPerTrack() * Dsk::sectorSize())) / Dsk::blockSize();
    auto isUsed = [&](int b){ return b==0||b==1||used.contains(b); };
    QVector<int> freeBlocks;
    for (int b=2;b<totalBlocks;b++) if (!isUsed(b)) freeBlocks.push_back(b);
    int neededBlocks = (data.size() + blockSize() - 1) / blockSize();
    if (neededBlocks == 0) neededBlocks = 1;
    if (freeBlocks.size() < neededBlocks) { img.lastError = "Disk full"; return false; }

    for (int i=0;i<neededBlocks;i++) {
        QByteArray chunk = data.mid(i*blockSize(), blockSize());
        if (chunk.size() < blockSize()) chunk.append(QByteArray(blockSize()-chunk.size(), '\xE5'));
        writeBlock(img, freeBlocks[i], chunk);
    }

    QByteArray name11 = toAmsName(amsName);
    int remainingRecords = (data.size() + 127) / 128;
    if (remainingRecords == 0) remainingRecords = 1;
    int blocksPerExtent = big ? 8 : 16;
    int recsPerExtent = blocksPerExtent * 8;
    int extent = 0;
    int blockIdx = 0;
    int maxExtents = 64;
    while ((blockIdx < neededBlocks || extent == 0) && extent < maxExtents) {
        int slot = -1;
        if (!findFreeDirSlot(dir, slot)) { img.lastError = "Directory full"; return false; }
        unsigned char *e = reinterpret_cast<unsigned char*>(dir.data() + slot*32);
        memset(e, 0, 32);
        e[0] = user;
        for (int i=0;i<11;i++) e[1+i] = (unsigned char)name11[i];
        e[12] = extent & 0x1F;
        e[13] = 0;
        e[14] = (extent >> 5) & 0x3F;
        int recsThis = qMin(remainingRecords, recsPerExtent);
        e[15] = (unsigned char)recsThis;
        QVector<int> bl;
        for (int b=0;b<blocksPerExtent && blockIdx < neededBlocks;b++) bl.push_back(freeBlocks[blockIdx++]);
        putEntryBlocks(e, big, bl);
        remainingRecords -= recsThis;
        extent++;
        if (blockIdx >= neededBlocks) break;
    }
    for (int b=0;b<2;b++) writeBlock(img, b, dir.mid(b*blockSize(), blockSize()));
    return true;
}

bool Dsk::addFile(DskImage &img, const QString &hostPath, const QString &amsNameOverride, bool forceAscii, bool cleanAmsdosHeaders) {
    QFile f(hostPath);
    if (!f.open(QIODevice::ReadOnly)) { img.lastError = "Cannot open input file"; return false; }
    QByteArray data = f.readAll();
    QString amsName = amsNameOverride.isEmpty() ? QFileInfo(hostPath).fileName() : amsNameOverride;
    QString norm = amsToDisplay(toAmsName(amsName));

    bool hasHeader = Amsdos::isValid(data.left(128));
    if (forceAscii && hasHeader) {
        // strip header
        data = data.mid(128);
        hasHeader = false;
    } else if (hasHeader && cleanAmsdosHeaders) {
        QByteArray hdr = Amsdos::cleanHeader(data.left(128));
        data = hdr + data.mid(128);
    } else if (!hasHeader && !forceAscii) {
        // import as raw/binary without header (as ManageDsk -A does)
        // keep as-is
    }
    return writeFileData(img, norm, 0, data);
}

bool Dsk::addFileWithHeader(DskImage &img, const QString &hostPath, const QString &amsName, uint8_t type, uint16_t load, uint16_t entry, bool cleanAmsdosHeaders) {
    QFile f(hostPath);
    if (!f.open(QIODevice::ReadOnly)) { img.lastError = "Cannot open input file"; return false; }
    QByteArray data = f.readAll();
    // strip existing header if present
    if (Amsdos::isValid(data.left(128))) data = data.mid(128);
    QByteArray hdr = Amsdos::make(amsToDisplay(toAmsName(amsName)), type, load, entry, data.size());
    if (cleanAmsdosHeaders) hdr = Amsdos::cleanHeader(hdr);
    QByteArray full = hdr + data;
    // pad to 128? not required
    return writeFileData(img, amsToDisplay(toAmsName(amsName)), 0, full);
}

bool Dsk::exportFile(const DskImage &img, const CatalogEntry &entry, const QString &hostPath, bool cleanAmsdosHeaders) {
    QByteArray data = readFileData(img, entry);
    if (cleanAmsdosHeaders && data.size() >= 128 && Amsdos::looksLikeHeader(data.left(128))) {
        data = Amsdos::cleanHeader(data.left(128)) + data.mid(128);
    }
    QFile f(hostPath);
    if (!f.open(QIODevice::WriteOnly)) return false;
    return f.write(data) == data.size();
}

bool Dsk::deleteFile(DskImage &img, const CatalogEntry &entry) {
    QByteArray dir;
    for (int b=0; b<2; b++) dir.append(readBlock(img, b));
    int entryCount = dir.size() / 32;
    bool found = false;
    for (int i=0;i<entryCount;i++) {
        unsigned char *e = reinterpret_cast<unsigned char*>(dir.data() + i*32);
        uint8_t user = e[0]; if (user == 0xE5 || user > 15) continue;
        QByteArray name11(reinterpret_cast<const char*>(e+1), 11);
        QByteArray clean = name11; for (int k=0;k<clean.size();k++) clean[k] = (char)(clean[k] & 0x7F);
        QString disp = amsToDisplay(clean);
        if (disp == entry.filename && user == entry.user) {
            e[0] = 0xE5;
            found = true;
        }
    }
    if (!found) { img.lastError = "File not found"; return false; }
    for (int b=0;b<2;b++) writeBlock(img, b, dir.mid(b*blockSize(), blockSize()));
    return true;
}

bool Dsk::renameFile(DskImage &img, const CatalogEntry &entry, const QString &newName, uint8_t newUser) {
    QByteArray dir;
    for (int b=0; b<2; b++) dir.append(readBlock(img, b));
    int entryCount = dir.size() / 32;
    QByteArray name11 = toAmsName(newName);
    bool found = false;
    for (int i=0;i<entryCount;i++) {
        unsigned char *e = reinterpret_cast<unsigned char*>(dir.data() + i*32);
        uint8_t user = e[0]; if (user == 0xE5 || user > 15) continue;
        QByteArray n11(reinterpret_cast<const char*>(e+1), 11);
        QByteArray clean = n11; for (int k=0;k<clean.size();k++) clean[k] = (char)(clean[k] & 0x7F);
        QString disp = amsToDisplay(clean);
        if (disp == entry.filename && user == entry.user) {
            e[0] = newUser;
            for (int k=0;k<11;k++) e[1+k] = (unsigned char)name11[k];
            found = true;
        }
    }
    if (!found) { img.lastError = "File not found"; return false; }
    for (int b=0;b<2;b++) writeBlock(img, b, dir.mid(b*blockSize(), blockSize()));
    return true;
}

// ---------------------------------------------------------------------------
// Extended helper operations
// ---------------------------------------------------------------------------

QVector<int> Dsk::blockList(const DskImage &img, const CatalogEntry &entry) {
    QByteArray dir;
    for (int b=0; b<2; b++) dir.append(readBlock(img, b));
    int entryCount = dir.size() / 32;
    bool big = isBigDisk(img);
    QMap<int, QVector<int>> extBlocks;
    for (int i=0;i<entryCount;i++) {
        const unsigned char *e = reinterpret_cast<const unsigned char*>(dir.constData() + i*32);
        uint8_t user = e[0]; if (user == 0xE5 || user > 15) continue;
        QByteArray name11(reinterpret_cast<const char*>(e+1), 11);
        QByteArray clean = name11; for (int k=0;k<clean.size();k++) clean[k] = (char)(clean[k] & 0x7F);
        QString disp = amsToDisplay(clean);
        if (disp != entry.filename || user != entry.user) continue;
        int extent = (e[12] & 0x1F) | ((e[14] & 0x3F) << 5);
        extBlocks[extent] = entryBlocksOf(e, big);
    }
    QVector<int> out;
    QList<int> keys = extBlocks.keys();
    std::sort(keys.begin(), keys.end());
    for (int ext : keys) out.append(extBlocks[ext]);
    return out;
}

bool Dsk::writeBlocks(DskImage &img, const QVector<int> &blocks, const QByteArray &data) {
    for (int i=0;i<blocks.size();i++) {
        QByteArray chunk = data.mid(i*blockSize(), blockSize());
        if (chunk.size() < blockSize()) chunk.append(QByteArray(blockSize()-chunk.size(), '\xE5'));
        if (!writeBlock(img, blocks[i], chunk)) return false;
    }
    return true;
}

QVector<DirEntryRaw> Dsk::rawDirectory(const DskImage &img) {
    QVector<DirEntryRaw> out;
    QByteArray dir;
    for (int b=0; b<2; b++) dir.append(readBlock(img, b));
    int entryCount = dir.size() / 32;
    for (int i=0;i<entryCount;i++) {
        const unsigned char *e = reinterpret_cast<const unsigned char*>(dir.constData() + i*32);
        if (e[0] == 0xE5 || e[0] > 15) continue;
        DirEntryRaw d;
        d.index = i;
        d.user = e[0];
        d.name11 = QByteArray(reinterpret_cast<const char*>(e+1), 11);
        QByteArray clean = d.name11;
        for (int k=0;k<clean.size();k++) clean[k] = (char)(clean[k] & 0x7F);
        d.filename = amsToDisplay(clean);
        d.extent = (e[12] & 0x1F) | ((e[14] & 0x3F) << 5);
        d.records = e[15];
        d.blocks = entryBlocksOf(e, isBigDisk(img));
        out.push_back(d);
    }
    return out;
}

bool Dsk::setEntryAttributes(DskImage &img, const CatalogEntry &entry, bool readOnly, bool hidden) {
    QByteArray dir;
    for (int b=0; b<2; b++) dir.append(readBlock(img, b));
    int entryCount = dir.size() / 32;
    bool found = false;
    for (int i=0;i<entryCount;i++) {
        unsigned char *e = reinterpret_cast<unsigned char*>(dir.data() + i*32);
        uint8_t user = e[0]; if (user == 0xE5 || user > 15) continue;
        QByteArray name11(reinterpret_cast<const char*>(e+1), 11);
        QByteArray clean = name11; for (int k=0;k<clean.size();k++) clean[k] = (char)(clean[k] & 0x7F);
        if (amsToDisplay(clean) != entry.filename || user != entry.user) continue;
        if (readOnly) e[9] |= 0x80; else e[9] &= 0x7F;
        if (hidden) e[10] |= 0x80; else e[10] &= 0x7F;
        found = true;
    }
    if (!found) { img.lastError = "File not found"; return false; }
    for (int b=0;b<2;b++) writeBlock(img, b, dir.mid(b*blockSize(), blockSize()));
    return true;
}

bool Dsk::updateEntryNameUser(DskImage &img, const CatalogEntry &entry, const QString &newName, uint8_t user) {
    QByteArray dir;
    for (int b=0; b<2; b++) dir.append(readBlock(img, b));
    int entryCount = dir.size() / 32;
    QByteArray name11 = toAmsName(newName);
    bool found = false;
    for (int i=0;i<entryCount;i++) {
        unsigned char *e = reinterpret_cast<unsigned char*>(dir.data() + i*32);
        uint8_t u = e[0]; if (u == 0xE5 || u > 15) continue;
        QByteArray n11(reinterpret_cast<const char*>(e+1), 11);
        QByteArray clean = n11; for (int k=0;k<clean.size();k++) clean[k] = (char)(clean[k] & 0x7F);
        if (amsToDisplay(clean) != entry.filename || u != entry.user) continue;
        e[0] = user;
        for (int k=0;k<11;k++) {
            uint8_t attr = (uint8_t)e[1+k] & 0x80;
            e[1+k] = (uint8_t)name11[k] | attr;
        }
        found = true;
    }
    if (!found) { img.lastError = "File not found"; return false; }
    for (int b=0;b<2;b++) writeBlock(img, b, dir.mid(b*blockSize(), blockSize()));
    // also update the AMSDOS header name when present
    CatalogEntry renamed = entry;
    renamed.filename = amsToDisplay(toAmsName(newName));
    renamed.user = user;
    QByteArray data = readFileData(img, renamed);
    if (data.size() >= 128 && Amsdos::isValid(data.left(128))) {
        QByteArray hdr = data.left(128);
        QByteArray hdrName = toAmsName(newName);
        for (int k=0;k<11;k++) hdr[1+k] = hdrName[k];
        uint16_t sum = 0;
        for (int k=0;k<67;k++) sum += (uint8_t)hdr[k];
        hdr[67] = (char)(sum & 0xFF);
        hdr[68] = (char)((sum >> 8) & 0xFF);
        data = hdr + data.mid(128);
        QVector<int> blocks = blockList(img, renamed);
        writeBlocks(img, blocks, data);
    }
    return true;
}

bool Dsk::updateAmsdosHeader(DskImage &img, const CatalogEntry &entry, uint8_t type, uint16_t load, uint16_t entryAddr) {
    QByteArray data = readFileData(img, entry);
    if (data.size() < 128 || !Amsdos::looksLikeHeader(data.left(128))) {
        img.lastError = "No AMSDOS header";
        return false;
    }
    QByteArray hdr = data.left(128);
    hdr[18] = (char)type;
    hdr[21] = (char)(load & 0xFF);
    hdr[22] = (char)((load >> 8) & 0xFF);
    hdr[26] = (char)(entryAddr & 0xFF);
    hdr[27] = (char)((entryAddr >> 8) & 0xFF);
    uint16_t sum = 0;
    for (int k=0;k<67;k++) sum += (uint8_t)hdr[k];
    hdr[67] = (char)(sum & 0xFF);
    hdr[68] = (char)((sum >> 8) & 0xFF);
    data = hdr + data.mid(128);
    QVector<int> blocks = blockList(img, entry);
    if (blocks.isEmpty()) { img.lastError = "No data blocks"; return false; }
    return writeBlocks(img, blocks, data);
}
