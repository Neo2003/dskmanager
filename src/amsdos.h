#pragma once
#include <QByteArray>
#include <QString>
#include <cstdint>

struct AmsdosHeader {
    uint8_t user = 0;
    char name[8] = {' ',' ',' ',' ',' ',' ',' ',' '};
    char ext[3] = {' ',' ',' '};
    uint8_t type = 0; // 0 basic,1 protected,2 binary
    uint16_t dataLength = 0; // length in this block (or logical length mod 128 related)
    uint16_t loadAddress = 0;
    uint16_t logicalLength = 0;
    uint16_t entryAddress = 0;
    uint32_t realLength = 0; // 24-bit in header
    bool valid = false;
};

class Amsdos {
public:
    static bool isValid(const QByteArray &header128);
    static bool looksLikeHeader(const QByteArray &header128);
    static AmsdosHeader parse(const QByteArray &header128);
    static QByteArray make(const QString &amsName, uint8_t type, uint16_t load, uint16_t entry, uint32_t realLength);
    static uint16_t checksum(const QByteArray &header128);
    static QString formatName(const AmsdosHeader &h);
    static QString normalizeFileName(const QString &input); // to 8.3 AMSDOS
    static QByteArray cleanHeader(const QByteArray &header128);
};
