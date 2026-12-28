#pragma once
#include <QByteArray>
#include <QString>
#include <QVector>
#include <cstdint>

struct DskSector {
    uint8_t c = 0, h = 0, r = 0, n = 0; // id
    uint16_t size = 0;
    uint8_t fdcStatus1 = 0, fdcStatus2 = 0;
    QByteArray data;
};

struct DskTrack {
    uint8_t track = 0;
    uint8_t side = 0;
    uint16_t sectorSize = 0; // nominal
    QVector<DskSector> sectors;
};

struct DskImage {
    QString name;
    bool extended = false;
    uint8_t tracks = 0;
    uint8_t sides = 0;
    QVector<DskTrack> tracksData; // index = track*sides + side
    QString lastError;

    bool isValid() const { return tracks > 0 && !tracksData.isEmpty(); }
};

struct CatalogEntry {
    QString filename;    // 8.3 display
    uint8_t user = 0;
    bool readOnly = false;
    bool hidden = false;
    bool system = false; // archived/sys attr bit
    QString typeName;    // BASIC/BINARY/ASCII/...
    uint32_t sizeBytes = 0;
    int firstBlock = -1;
    // raw dir entries indices (for operations)
    QVector<int> dirIndices;
    // AMSDOS info if present
    bool hasAmsdos = false;
    uint16_t loadAddress = 0;
    uint16_t entryAddress = 0;
    uint8_t amsdosType = 0;
    uint32_t amsdosLength = 0;
};

struct DirEntryRaw {
    int index = 0;
    uint8_t user = 0;
    QByteArray name11;   // raw 11 bytes (with attribute bits)
    QString filename;    // display name
    int extent = 0;
    int records = 0;
    QVector<int> blocks;
};

class Dsk {
public:
    static DskImage load(const QString &path);
    static bool save(const DskImage &img, const QString &path);
    static DskImage createBlank(int tracks = 40, int sides = 1, bool extended = false);

    static QVector<CatalogEntry> catalog(const DskImage &img);
    static bool addFile(DskImage &img, const QString &hostPath, const QString &amsNameOverride = QString(), bool forceAscii = false, bool cleanAmsdosHeaders = true);
    static bool addFileWithHeader(DskImage &img, const QString &hostPath, const QString &amsName, uint8_t type, uint16_t load, uint16_t entry, bool cleanAmsdosHeaders = true);
    static bool exportFile(const DskImage &img, const CatalogEntry &entry, const QString &hostPath, bool cleanAmsdosHeaders = true);
    static bool deleteFile(DskImage &img, const CatalogEntry &entry);
    static bool renameFile(DskImage &img, const CatalogEntry &entry, const QString &newName, uint8_t newUser);

    static QByteArray readFileData(const DskImage &img, const CatalogEntry &entry);
    static bool writeFileData(DskImage &img, const QString &amsName, uint8_t user, const QByteArray &data);
    static QVector<int> blockList(const DskImage &img, const CatalogEntry &entry);
    static bool writeBlocks(DskImage &img, const QVector<int> &blocks, const QByteArray &data);
    static QVector<DirEntryRaw> rawDirectory(const DskImage &img);
    static bool setEntryAttributes(DskImage &img, const CatalogEntry &entry, bool readOnly, bool hidden);
    static bool updateEntryNameUser(DskImage &img, const CatalogEntry &entry, const QString &newName, uint8_t user);
    static bool updateAmsdosHeader(DskImage &img, const CatalogEntry &entry, uint8_t type, uint16_t load, uint16_t entryAddr);

    static DskSector* findSector(DskImage &img, int track, int side, uint8_t sectorId);
    static const DskSector* findSectorConst(const DskImage &img, int track, int side, uint8_t sectorId);
    static int blockSize() { return 1024; }
    static int sectorSize() { return 512; }
    static int sectorsPerTrack() { return 9; }
    static int dirTrack() { return 0; }
};
