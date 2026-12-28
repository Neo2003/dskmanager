#include "viewers.h"
#include "amsdos.h"
#include "basic.h"
#include "z80.h"
#include "palettedialog.h"
#include "ui_fileinfodialog.h"
#include "ui_fileviewerdialog.h"
#include "ui_directorydialog.h"
#include "ui_sectordialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QImage>
#include <QPixmap>
#include <QRegularExpression>
#include <QFile>
#include <climits>

// ---------------------------------------------------------------------------
// FileInfoDialog
// ---------------------------------------------------------------------------

static void wireHexDecPair(QLineEdit *hexEdit, QLineEdit *decEdit, quint32 value, bool readOnly)
{
    auto fmtHex = [](uint v) { return "0x" + QString("%1").arg(v, 4, 16, QChar('0')).toUpper(); };
    hexEdit->setText(fmtHex(value));
    decEdit->setText(QString::number(value));
    if (readOnly) { hexEdit->setReadOnly(true); decEdit->setReadOnly(true); }
    QObject::connect(hexEdit, &QLineEdit::textEdited, decEdit, [hexEdit, decEdit](const QString &t) {
        bool ok = false;
        QString s = t.trimmed();
        if (s.startsWith("0x", Qt::CaseInsensitive)) s = s.mid(2);
        uint v = s.toUInt(&ok, 16);
        if (ok) { decEdit->blockSignals(true); decEdit->setText(QString::number(v)); decEdit->blockSignals(false); }
    });
    QObject::connect(decEdit, &QLineEdit::textEdited, hexEdit, [hexEdit, decEdit](const QString &t) {
        bool ok = false;
        uint v = t.toUInt(&ok, 10);
        if (ok) { hexEdit->blockSignals(true); hexEdit->setText("0x" + QString("%1").arg(v, 4, 16, QChar('0')).toUpper()); hexEdit->blockSignals(false); }
    });
}

FileInfoDialog::FileInfoDialog(DskImage &img, const CatalogEntry &entry, bool cleanHeaders, QWidget *parent)
    : QDialog(parent), m_img(img), m_entry(entry), m_cleanHeaders(cleanHeaders)
{
    // Widgets and layout come from fileinfodialog.ui (editable in Qt Designer).
    Ui::FileInfoDialog ui;
    ui.setupUi(this);
    m_nameEdit = ui.nameEdit;
    m_userEdit = ui.userEdit;
    m_typeCombo = ui.typeCombo;
    m_roCheck = ui.roCheck;
    m_hiddenCheck = ui.hiddenCheck;
    m_loadHex = ui.loadHex;   m_loadDec = ui.loadDec;
    m_lenHex = ui.lenHex;     m_lenDec = ui.lenDec;
    m_entryHex = ui.entryHex; m_entryDec = ui.entryDec;

    m_nameEdit->setText(entry.filename);
    m_userEdit->setText(QString::number(entry.user));
    m_typeCombo->addItem("BASIC", 0);
    m_typeCombo->addItem("BASIC protégé", 1);
    m_typeCombo->addItem("BINAIRE", 2);
    int idx = m_typeCombo->findData(entry.amsdosType);
    if (idx >= 0) m_typeCombo->setCurrentIndex(idx);
    m_roCheck->setChecked(entry.readOnly);
    m_hiddenCheck->setChecked(entry.hidden);

    wireHexDecPair(m_loadHex, m_loadDec, entry.loadAddress, false);
    quint32 displayLen = (entry.hasAmsdos && entry.amsdosLength > 0) ? entry.amsdosLength : entry.sizeBytes;
    wireHexDecPair(m_lenHex, m_lenDec, displayLen, true);
    wireHexDecPair(m_entryHex, m_entryDec, entry.entryAddress, false);

    ui.buttonBox->button(QDialogButtonBox::Ok)->setText("Valider");
    ui.buttonBox->button(QDialogButtonBox::Cancel)->setText("Annuler");
    connect(ui.buttonBox, &QDialogButtonBox::accepted, this, [this]() { applyChanges(); });
    connect(ui.buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void FileInfoDialog::applyChanges()
{
    CatalogEntry e = m_entry;
    bool ok = true;
    QString errors;

    QString loadTxt = m_loadHex->text().trimmed();
    if (loadTxt.startsWith("0x", Qt::CaseInsensitive)) loadTxt = loadTxt.mid(2);
    uint newLoad = loadTxt.toUInt(&ok, 16);
    if (!ok) { QMessageBox::warning(this, "Erreur", "Adresse de début invalide."); return; }
    bool ok2 = true;
    QString entryTxt = m_entryHex->text().trimmed();
    if (entryTxt.startsWith("0x", Qt::CaseInsensitive)) entryTxt = entryTxt.mid(2);
    uint newEntry = entryTxt.toUInt(&ok2, 16);
    if (!ok2) { QMessageBox::warning(this, "Erreur", "Point d'entrée invalide."); return; }
    bool ok3 = true;
    int newUser = m_userEdit->text().toInt(&ok3);
    if (!ok3 || newUser < 0 || newUser > 15) { QMessageBox::warning(this, "Erreur", "User doit être entre 0 et 15."); return; }

    if (m_entry.hasAmsdos) {
        uint8_t type = (uint8_t)m_typeCombo->currentData().toInt();
        if (!Dsk::updateAmsdosHeader(m_img, e, type, (uint16_t)newLoad, (uint16_t)newEntry))
            errors += "En-tête: " + m_img.lastError + "\n";
    }
    QString newName = m_nameEdit->text().trimmed();
    if (newName != e.filename || newUser != e.user) {
        if (!Dsk::updateEntryNameUser(m_img, e, newName, (uint8_t)newUser))
            errors += "Renommage: " + m_img.lastError + "\n";
        e.filename = newName;
        e.user = (uint8_t)newUser;
    }
    if (!Dsk::setEntryAttributes(m_img, e, m_roCheck->isChecked(), m_hiddenCheck->isChecked()))
        errors += "Attributs: " + m_img.lastError + "\n";

    if (!errors.isEmpty()) {
        QMessageBox::warning(this, "Erreur", errors);
        return;
    }
    m_applied = true;
    accept();
}

// ---------------------------------------------------------------------------
// FileViewerDialog
// ---------------------------------------------------------------------------

// Palette par défaut des 16 stylos (numéros de couleurs CPC), identique à l'exe original.
static const int kDefaultPenPalette[16] = {
    1, 24, 20, 6, 26, 0, 2, 8, 10, 12, 14, 16, 18, 22, 3, 4
};

FileViewerDialog::FileViewerDialog(const QByteArray &data, const QString &name, quint16 loadAddress, QWidget *parent)
    : QDialog(parent), m_name(name), m_load(loadAddress)
{
    // Widgets and layout come from fileviewerdialog.ui (editable in Qt Designer).
    Ui::FileViewerDialog ui;
    ui.setupUi(this);
    m_text = ui.textEdit;
    m_image = ui.imageLabel;
    m_stack = ui.stack;
    m_hexRadio = ui.hexRadio;
    m_damsRadio = ui.damsRadio;
    m_listingRadio = ui.listingRadio;
    m_disasmRadio = ui.disasmRadio;
    m_videoRadio = ui.videoRadio;
    m_wrapCheck = ui.wrapCheck;
    m_addrEdit = ui.addrEdit;

    // Video-memory mode controls (same as original ManageDsk)
    m_flatCheck = ui.flatCheck;
    m_mode0Radio = ui.mode0Radio;
    m_mode1Radio = ui.mode1Radio;
    m_mode2Radio = ui.mode2Radio;
    m_offsetLabel = ui.offsetLabel;
    m_colsSpin = ui.columnsSpin;
    m_linesSpin = ui.linesSpin;
    m_videoBottomWidget = ui.videoBottomWidget;
    m_addrWidget = ui.addrWidget;
    m_columnsWidget = ui.columnsWidget;
    m_linesWidget = ui.linesWidget;
    m_paletteButtons = {
        ui.palette0, ui.palette1, ui.palette2, ui.palette3,
        ui.palette4, ui.palette5, ui.palette6, ui.palette7,
        ui.palette8, ui.palette9, ui.palette10, ui.palette11,
        ui.palette12, ui.palette13, ui.palette14, ui.palette15
    };
    m_palette.clear();
    for (int i = 0; i < 16; i++) m_palette.append(PenColour::fromCpc(kDefaultPenPalette[i]));
    m_videoMode = 1; // original default: Mode 1
    m_mode1Radio->setChecked(true);

    m_data = data;
    if (m_data.size() >= 128 && Amsdos::looksLikeHeader(m_data.left(128)))
        m_data = m_data.mid(128);
    setWindowTitle(QString("Voir fichier : %1").arg(name));
    QFont mono("Monospace", 10);
    mono.setStyleHint(QFont::TypeWriter);
    m_text->setFont(mono);
    m_addrEdit->setText(QString("%1").arg(m_load, 4, 16, QChar('0')).toUpper());

    connect(ui.saveButton, &QPushButton::clicked, this, &FileViewerDialog::saveAs);
    for (auto *r : {m_hexRadio, m_damsRadio, m_listingRadio, m_disasmRadio, m_videoRadio})
        connect(r, &QRadioButton::toggled, this, [this](bool on) { if (on) render(); });
    connect(m_wrapCheck, &QCheckBox::toggled, this, [this](bool) {
        if (m_listingRadio->isChecked()) render();
    });
    connect(m_addrEdit, &QLineEdit::editingFinished, this, [this]() {
        if (m_damsRadio->isChecked() || m_disasmRadio->isChecked()) render();
    });

    connect(m_flatCheck, &QCheckBox::toggled, this, [this](bool) {
        if (m_videoRadio->isChecked()) render();
    });
    connect(m_colsSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) {
        if (m_videoRadio->isChecked()) render();
    });
    connect(m_linesSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) {
        if (m_videoRadio->isChecked()) render();
    });
    connect(m_mode0Radio, &QRadioButton::toggled, this, [this](bool on) {
        if (!on) return;
        m_videoMode = 0;
        updatePaletteButtons();
        if (m_videoRadio->isChecked()) render();
    });
    connect(m_mode1Radio, &QRadioButton::toggled, this, [this](bool on) {
        if (!on) return;
        m_videoMode = 1;
        updatePaletteButtons();
        if (m_videoRadio->isChecked()) render();
    });
    connect(m_mode2Radio, &QRadioButton::toggled, this, [this](bool on) {
        if (!on) return;
        m_videoMode = 2;
        updatePaletteButtons();
        if (m_videoRadio->isChecked()) render();
    });
    for (int i = 0; i < m_paletteButtons.size(); i++) {
        connect(m_paletteButtons[i], &QPushButton::clicked, this, [this, i]() {
            choosePaletteColour(i);
        });
    }
    updatePaletteButtons();

    // default mode follows the AMSDOS type: BASIC -> listing, BINARY -> disassembly
    bool hasHdr = data.size() >= 128 && Amsdos::looksLikeHeader(data.left(128));
    quint8 amsType = hasHdr ? (quint8)data[18] : 0xFF;
    bool basic = (hasHdr && amsType == 0) || name.endsWith(".BAS", Qt::CaseInsensitive);
    m_listingRadio->setEnabled(basic); // comme l'original : listing réservé aux BASIC
    if (basic)
        m_listingRadio->setChecked(true);
    else if (hasHdr && amsType == 2)
        m_disasmRadio->setChecked(true);
    else
        m_hexRadio->setChecked(true);
    render();
}

void FileViewerDialog::updateVideoControls()
{
    bool video = m_videoRadio && m_videoRadio->isChecked();
    bool listing = m_listingRadio && m_listingRadio->isChecked();
    bool disasm = (m_damsRadio && m_damsRadio->isChecked()) || (m_disasmRadio && m_disasmRadio->isChecked());
    m_flatCheck->setVisible(video);
    m_offsetLabel->setVisible(video);
    m_columnsWidget->setVisible(video);
    m_linesWidget->setVisible(video);
    m_videoBottomWidget->setVisible(video);
    m_addrWidget->setVisible(disasm);
    m_wrapCheck->setVisible(listing);
    if (video) {
        m_offsetLabel->setText("Offset : #0000");
        updatePaletteButtons();
    }
}

void FileViewerDialog::updatePaletteButtons()
{
    int count = (m_videoMode == 0) ? 16 : (m_videoMode == 1 ? 4 : 2);
    for (int i = 0; i < m_paletteButtons.size(); i++) {
        QPushButton *btn = m_paletteButtons[i];
        if (!btn) continue;
        btn->setVisible(i < count);
        if (i < m_palette.size()) {
            const QColor c = m_palette[i].toQColor();
            btn->setStyleSheet(QString("QPushButton { background-color: rgb(%1,%2,%3); border: 1px solid #606060; }")
                               .arg(c.red()).arg(c.green()).arg(c.blue()));
            btn->setToolTip(m_palette[i].describe());
        }
    }
}

void FileViewerDialog::choosePaletteColour(int pen)
{
    if (pen < 0 || pen >= m_palette.size()) return;
    PaletteDialog dlg(m_palette[pen], this);
    if (dlg.exec() != QDialog::Accepted) return;
    m_palette[pen] = dlg.result();
    updatePaletteButtons();
    if (m_videoRadio->isChecked()) render();
}

void FileViewerDialog::render()
{
    updateVideoControls();
    if (m_videoRadio && m_videoRadio->isChecked()) {
        QImage img = renderVideo();
        m_image->setPixmap(QPixmap::fromImage(img));
        m_stack->setCurrentIndex(1);
        return;
    }
    m_stack->setCurrentIndex(0);

    QString text;
    if (m_hexRadio->isChecked()) {
        for (int off = 0; off < m_data.size(); off += 16) {
            QString line = QString("%1  ").arg(off, 4, 16, QChar('0')).toUpper();
            QString ascii;
            for (int i = 0; i < 16; i++) {
                if (off + i < m_data.size()) {
                    quint8 b = (quint8)m_data[off + i];
                    line += QString("%1 ").arg(b, 2, 16, QChar('0')).toUpper();
                    ascii += (b >= 0x20 && b < 0x7F) ? QChar(b) : QChar('.');
                } else {
                    line += "   ";
                }
            }
            text += line + " " + ascii + "\n";
        }
    } else if (m_listingRadio->isChecked()) {
        text = Basic::listing(m_data, m_wrapCheck->isChecked());
    } else {
        quint16 addr = 0;
        bool ok = false;
        quint16 start = m_addrEdit->text().trimmed().toUShort(&ok, 16);
        if (ok) addr = start;
        bool dams = m_damsRadio->isChecked();
        int off = 0;
        while (off < m_data.size()) {
            Z80Insn ins = Z80::disassemble(m_data, off, addr);
            if (ins.len <= 0) ins.len = 1;
            QString bytes;
            for (int i = 0; i < ins.len; i++)
                bytes += QString("%1 ").arg((quint8)(off + i < m_data.size() ? m_data[off + i] : 0), 2, 16, QChar('0')).toUpper();
            QString line = QString("%1 %2  %3").arg(addr, 4, 16, QChar('0')).arg(bytes.leftJustified(9)).arg(ins.text).toUpper();
            if (dams) {
                QString annot;
                if (ins.text.startsWith("LD (") || ins.text.startsWith("POKE"))
                    annot = "WRITE";
                else if (ins.text.contains(",(") || ins.text.startsWith("LD A,(") || ins.text.startsWith("LD HL,("))
                    annot = "READ";
                else if (ins.text.startsWith("CALL"))
                    annot = "CALL";
                else if (ins.text.startsWith("RET") || ins.text.startsWith("JP"))
                    annot = "END";
                if (!annot.isEmpty()) line += "    ; " + annot;
            }
            text += line + "\n";
            addr += ins.len;
            off += ins.len;
        }
    }
    m_text->setPlainText(text);
}

QImage FileViewerDialog::renderVideo() const
{
    // Rendu identique à ManageDsk :
    //  - bitmap 640x400 (chaque pixel CPC est large de 2 et haut de 2)
    //  - Mode 0 : 160x200, 4 bits/pixel (2 pixels par octet, entrelacés)
    //  - Mode 1 : 320x200, 2 bits/pixel (4 pixels par octet, entrelacés)
    //  - Mode 2 : 640x200, 1 bit/pixel
    //  - lignes/colonnes centrees dans les 80 octets x 200 lignes
    const int cols = m_colsSpin ? m_colsSpin->value() : 80;
    const int lines = m_linesSpin ? m_linesSpin->value() : 200;
    const bool flat = m_flatCheck && m_flatCheck->isChecked();
    const int mode = m_videoMode;

    auto penRgb = [this](int pen) -> QRgb {
        const PenColour pc = (pen >= 0 && pen < m_palette.size()) ? m_palette[pen] : PenColour::fromCpc(0);
        const QColor c = pc.toQColor();
        return qRgb(c.red(), c.green(), c.blue());
    };

    QImage img(640, 400, QImage::Format_RGB32);
    img.fill(penRgb(0));
    const int leftByte = qMax(0, (80 - cols) / 2);
    const int topLine = qMax(0, (200 - lines) / 2);

    for (int y = 0; y < lines; y++) {
        int cy = topLine + y;
        if (cy >= 200) break;
        int base = flat ? (y * cols) : ((y >> 3) * cols + (y & 7) * 0x800);
        QRgb *row1 = reinterpret_cast<QRgb *>(img.scanLine(cy * 2));
        QRgb *row2 = reinterpret_cast<QRgb *>(img.scanLine(cy * 2 + 1));
        for (int col = 0; col < cols; col++) {
            int addr = base + col;
            quint8 b = (addr >= 0 && addr < m_data.size()) ? (quint8)m_data[addr] : 0;
            int x0 = (leftByte + col) * 8;
            if (x0 >= 640) break;
            auto put = [&](int px, QRgb c) {
                if (x0 + px < 640) { row1[x0 + px] = c; row2[x0 + px] = c; }
            };
            if (mode == 0) {
                int p1 = ((b >> 7) & 1) | (((b >> 3) & 1) << 1)
                       | (((b >> 5) & 1) << 2) | (((b >> 1) & 1) << 3);
                int p2 = ((b >> 6) & 1) | (((b >> 2) & 1) << 1)
                       | (((b >> 4) & 1) << 2) | ((b & 1) << 3);
                QRgb c1 = penRgb(p1), c2 = penRgb(p2);
                for (int k = 0; k < 4; k++) { put(k, c1); put(4 + k, c2); }
            } else if (mode == 1) {
                int pens[4] = {
                    ((b >> 7) & 1) | (((b >> 3) & 1) << 1),
                    ((b >> 6) & 1) | (((b >> 2) & 1) << 1),
                    ((b >> 5) & 1) | (((b >> 1) & 1) << 1),
                    ((b >> 4) & 1) | ((b & 1) << 1)
                };
                for (int k = 0; k < 4; k++) {
                    QRgb c = penRgb(pens[k]);
                    put(k * 2, c);
                    put(k * 2 + 1, c);
                }
            } else {
                for (int k = 0; k < 8; k++) {
                    int pen = (b >> (7 - k)) & 1;
                    put(k, penRgb(pen));
                }
            }
        }
    }
    return img;
}

void FileViewerDialog::saveAs()
{
    QString suggested = m_videoRadio->isChecked() ? (m_name + ".png") : m_name;
    QString path = QFileDialog::getSaveFileName(this, "Sauver sous", suggested, "Tous les fichiers (*)");
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        QMessageBox::critical(this, "Erreur", "Impossible d'écrire le fichier.");
        return;
    }
    if (m_videoRadio->isChecked()) {
        renderVideo().save(&f, "PNG");
    } else {
        f.write(m_text->toPlainText().toLatin1());
    }
    f.close();
}

// ---------------------------------------------------------------------------
// DirectoryDialog
// ---------------------------------------------------------------------------

DirectoryDialog::DirectoryDialog(const DskImage &img, QWidget *parent)
    : QDialog(parent), m_img(img)
{
    // Widgets and layout come from directorydialog.ui (editable in Qt Designer).
    Ui::DirectoryDialog ui;
    ui.setupUi(this);
    m_table = ui.table;
    m_hexCheck = ui.hexCheck;

    m_table->setColumnCount(5);
    m_table->setHorizontalHeaderLabels({"User", "Nom Fichier", "Page", "Taille", "Blocs"});
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->verticalHeader()->setVisible(false);

    connect(ui.cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_hexCheck, &QCheckBox::toggled, this, [this](bool) { refresh(); });
    refresh();
}

void DirectoryDialog::refresh()
{
    auto entries = Dsk::rawDirectory(m_img);
    m_table->setRowCount(entries.size());
    bool hex = m_hexCheck->isChecked();
    for (int i = 0; i < entries.size(); i++) {
        const auto &e = entries[i];
        m_table->setItem(i, 0, new QTableWidgetItem(QString::number(e.user)));
        m_table->setItem(i, 1, new QTableWidgetItem(e.filename));
        m_table->setItem(i, 2, new QTableWidgetItem(QString::number(e.extent)));
        m_table->setItem(i, 3, new QTableWidgetItem(QString::number(e.records)));
        QStringList blocks;
        for (int b : e.blocks)
            blocks << (hex ? QString("%1").arg(b, 2, 16, QChar('0')).toUpper() : QString::number(b));
        m_table->setItem(i, 4, new QTableWidgetItem(blocks.join(",")));
    }
}

// ---------------------------------------------------------------------------
// SectorDialog
// ---------------------------------------------------------------------------

SectorDialog::SectorDialog(const DskImage &img, QWidget *parent)
    : QDialog(parent), m_img(img)
{
    // Widgets and layout come from sectordialog.ui (editable in Qt Designer).
    Ui::SectorDialog ui;
    ui.setupUi(this);
    m_table = ui.table;
    m_dump = ui.dump;

    m_table->setColumnCount(6);
    m_table->setHorizontalHeaderLabels({"Piste", "Face", "Secteur", "Taille", "ST1", "ST2"});
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->verticalHeader()->setVisible(false);
    QFont mono("Monospace", 10);
    mono.setStyleHint(QFont::TypeWriter);
    m_dump->setFont(mono);

    int row = 0;
    int count = 0;
    for (const auto &t : m_img.tracksData) count += t.sectors.size();
    m_table->setRowCount(count);
    for (const auto &t : m_img.tracksData) {
        for (const auto &s : t.sectors) {
            m_table->setItem(row, 0, new QTableWidgetItem(QString::number(t.track)));
            m_table->setItem(row, 1, new QTableWidgetItem(QString::number(t.side)));
            m_table->setItem(row, 2, new QTableWidgetItem(QString("%1").arg(s.r, 2, 16, QChar('0')).toUpper()));
            m_table->setItem(row, 3, new QTableWidgetItem(QString::number(s.size)));
            m_table->setItem(row, 4, new QTableWidgetItem(QString("%1").arg(s.fdcStatus1, 2, 16, QChar('0')).toUpper()));
            m_table->setItem(row, 5, new QTableWidgetItem(QString("%1").arg(s.fdcStatus2, 2, 16, QChar('0')).toUpper()));
            row++;
        }
    }
    connect(m_table, &QTableWidget::cellClicked, this, [this](int r, int) { showSector(r); });
    if (m_table->rowCount() > 0) { m_table->selectRow(0); showSector(0); }
}

void SectorDialog::showSector(int row)
{
    int r = 0;
    for (const auto &t : m_img.tracksData) {
        for (const auto &s : t.sectors) {
            if (r == row) {
                QString text;
                for (int off = 0; off < s.data.size(); off += 16) {
                    QString line = QString("%1  ").arg(off, 4, 16, QChar('0')).toUpper();
                    QString ascii;
                    for (int i = 0; i < 16; i++) {
                        if (off + i < s.data.size()) {
                            quint8 b = (quint8)s.data[off + i];
                            line += QString("%1 ").arg(b, 2, 16, QChar('0')).toUpper();
                            ascii += (b >= 0x20 && b < 0x7F) ? QChar(b) : QChar('.');
                        } else line += "   ";
                    }
                    text += line + " " + ascii + "\n";
                }
                m_dump->setPlainText(text);
                return;
            }
            r++;
        }
    }
}
