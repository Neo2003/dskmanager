#pragma once
#include <QByteArray>
#include <QString>

namespace Basic {
// Decode a tokenized Locomotive BASIC program into a listing.
QString listing(const QByteArray &program, bool wrap40 = true);
QString keywordForToken(int token); // 0x80..0xFF, empty if unknown
}
