#pragma once
#include <QByteArray>
#include <QString>

struct Z80Insn {
    int len = 1;
    QString text;
};

namespace Z80 {
Z80Insn disassemble(const QByteArray &data, int offset, quint16 address = 0);
QString format(const QByteArray &data, int offset, quint16 address, int maxBytes = 4);
}
