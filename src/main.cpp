#include "mainwindow.h"
#include "dsk.h"
#include "amsdos.h"
#include <QApplication>
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QDir>
#include <QTextStream>
#include <cstdio>

static void cliMessage(const QString &msg) {
    QTextStream out(stdout);
    out << msg << "\n";
}

static QStringList collectFiles(const QString &mask) {
    QStringList result;
    QFileInfo fi(mask);
    QString dirPath = fi.path();
    QString nameFilter = fi.fileName();
    QDir dir(dirPath.isEmpty() ? "." : dirPath);
    if (nameFilter.contains('*') || nameFilter.contains('?')) {
        auto list = dir.entryInfoList({nameFilter}, QDir::Files);
        for (const auto &i : list) result << i.absoluteFilePath();
    } else {
        if (QFileInfo::exists(mask)) result << QFileInfo(mask).absoluteFilePath();
        else result << mask; // let add fail with message
    }
    return result;
}

int main(int argc, char *argv[]) {
    // Detect CLI mode: any arg starting with '-' that is one of our commands
    bool cliMode = false;
    for (int i=1;i<argc;i++) {
        QString a = QString::fromLocal8Bit(argv[i]);
        if (a.startsWith('-') && a.size() >= 2) { cliMode = true; break; }
    }

    if (cliMode) {
        QCoreApplication app(argc, argv);
        DskImage img;
        bool dirty = false;
        bool ok = true;

        auto ensureLoaded = [&]() -> bool {
            if (!img.isValid()) { cliMessage("Error: no DSK loaded/created. Use -C or -Ldsk first."); return false; }
            return true;
        };

        for (int i=1;i<argc;i++) {
            QString arg = QString::fromLocal8Bit(argv[i]);
            if (!arg.startsWith('-') || arg.size() < 2) continue;
            QChar cmd = arg[1].toUpper();
            QString opt = arg.mid(2);
            if (opt.isEmpty() && i + 1 < argc) {
                // allow "-S file" form
                QString next = QString::fromLocal8Bit(argv[i+1]);
                if (!next.startsWith('-')) { opt = next; i++; }
            }
            if (cmd == 'C') {
                img = Dsk::createBlank(40, 1, false);
                cliMessage("Created blank DSK (40 tracks, 1 side).");
                dirty = true;
            } else if (cmd == 'L') {
                img = Dsk::load(opt);
                if (!img.isValid()) { cliMessage("Error loading DSK: " + opt + " (" + img.lastError + ")"); return 2; }
                cliMessage("Loaded DSK: " + opt);
            } else if (cmd == 'S') {
                if (!ensureLoaded()) return 2;
                if (!Dsk::save(img, opt)) { cliMessage("Error saving DSK: " + opt); return 2; }
                cliMessage("Saved DSK: " + opt);
                dirty = false;
            } else if (cmd == 'A') {
                if (!ensureLoaded()) return 2;
                QStringList files = collectFiles(opt);
                if (files.isEmpty()) { cliMessage("No files matched: " + opt); }
                for (const QString &fpath : files) {
                    if (!Dsk::addFile(img, fpath, QFileInfo(fpath).fileName(), false, true)) {
                        cliMessage("Error adding " + fpath + ": " + img.lastError);
                        ok = false;
                    } else {
                        cliMessage("Added: " + QFileInfo(fpath).fileName());
                        dirty = true;
                    }
                }
            } else if (cmd == 'I') {
                // -Ipath/AMSNAME/TYPE/LOAD/ENTRY
                if (!ensureLoaded()) return 2;
                // parse: split by '/' but be careful with Windows paths in original; on linux we accept:
                // -I/abs/path/file.bin/NAME.EXT/BIN/16384/16384 or -Irelative/NAME.EXT/BAS/368
                // Strategy: split from the right
                QString rest = opt;
                QStringList parts = rest.split('/');
                if (parts.size() < 3) { cliMessage("Bad -I format: " + arg); return 2; }
                QString typeStr = parts.size() >= 3 ? parts[parts.size() - (parts.size()>=5?3:1)] : "";
                // Better: detect format by last tokens
                // Formats:
                //  path/NAME/TYPE/LOAD/ENTRY  (5 tail parts minimum context)
                //  path/NAME/TYPE/LOAD
                //  path/NAME/TYPE
                // We'll parse from right to left.
                QString pAms, pType, pLoad, pEntry;
                // try 5-part tail: name,type,load,entry
                auto isType = [](const QString &s){ QString u=s.toUpper(); return u=="BIN"||u=="BINARY"||u=="BAS"||u=="BASIC"||u=="ASC"||u=="ASCII"||u=="RAW"; };
                int n = parts.size();
                QString hostPath;
                uint16_t load=0, entry=0; uint8_t type=2; bool hasLoad=false, hasEntry=false;
                if (n >= 5 && isType(parts[n-3])) {
                    pAms = parts[n-4]; pType = parts[n-3]; pLoad = parts[n-2]; pEntry = parts[n-1];
                    hostPath = parts.mid(0, n-4).join('/');
                    hasLoad=true; hasEntry=true;
                } else if (n >= 4 && isType(parts[n-2])) {
                    pAms = parts[n-3]; pType = parts[n-2]; pLoad = parts[n-1];
                    hostPath = parts.mid(0, n-3).join('/');
                    hasLoad=true;
                } else if (n >= 3 && isType(parts[n-1])) {
                    pAms = parts[n-2]; pType = parts[n-1];
                    hostPath = parts.mid(0, n-2).join('/');
                } else {
                    cliMessage("Bad -I format (cannot detect TYPE): " + arg);
                    return 2;
                }
                QString tu = pType.toUpper();
                if (tu=="BAS"||tu=="BASIC") type = 0;
                else if (tu=="BIN"||tu=="BINARY") type = 2;
                else if (tu=="ASC"||tu=="ASCII") type = 0; // store as raw-ish; we'll just add raw
                else type = 2;
                if (hasLoad) load = pLoad.toUShort(nullptr, 0);
                if (hasEntry) entry = pEntry.toUShort(nullptr, 0);

                if (tu=="ASC"||tu=="ASCII") {
                    if (!Dsk::addFile(img, hostPath, pAms, true, true)) { cliMessage("Error adding " + hostPath + ": " + img.lastError); ok=false; }
                    else { cliMessage("Added (ASCII): " + pAms); dirty=true; }
                } else {
                    if (!Dsk::addFileWithHeader(img, hostPath, pAms, type, load, entry, true)) { cliMessage("Error adding " + hostPath + ": " + img.lastError); ok=false; }
                    else { cliMessage(QString("Added: %1 type=%2 load=%3 entry=%4").arg(pAms).arg(type).arg(load).arg(entry)); dirty=true; }
                }
            } else {
                cliMessage("Unknown option: " + arg);
            }
        }
        if (dirty) {
            cliMessage("Warning: DSK modified but not saved (use -Sname.dsk).");
        }
        return ok ? 0 : 1;
    }

    QApplication app(argc, argv);
    app.setApplicationName("ManageDskQt");
    app.setOrganizationName("ManageDskQt");
    MainWindow w;
    // If a file path is passed, open it.
    for (int i=1;i<argc;i++) {
        QString a = QString::fromLocal8Bit(argv[i]);
        if (!a.startsWith('-') && QFileInfo::exists(a)) { w.loadDsk(a); break; }
    }
    w.show();
    return app.exec();
}
