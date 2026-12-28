#include "dskpanel.h"
#include "amsdos.h"
#include "viewers.h"
#include "translation.h"
#include "dragdrop.h"
#include "ui_dskpanel.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QDragEnterEvent>
#include <QDropEvent>

DskPanel::DskPanel(QWidget *parent) : QWidget(parent)
{
    ui = new Ui::DskPanel;
    ui->setupUi(this);
    buildUi();
    refreshCatalog();
}

DskPanel::~DskPanel()
{
    delete ui;
}

QString DskPanel::tr2(const QString &fr) const
{
    return mdsTr(m_lang, fr);
}

void DskPanel::buildUi()
{
    // Widgets and layout come from dskpanel.ui (editable in Qt Designer).
    m_headerLabel = ui->headerLabel;
    m_table = ui->table;
    m_forceBin = ui->forceBin;
    m_forceAscii = ui->forceAscii;
    m_userChoice = ui->userChoice;
    m_expWithHeader = ui->expWithHeader;
    m_expWithoutHeader = ui->expWithoutHeader;
    m_pathEdit = ui->pathEdit;
    m_fileRow = ui->fileButtonLayout;
    m_diskRow = ui->diskButtonLayout;
    m_pathRow = ui->pathLayout;

    // translatable strings (French reference text is also in the .ui file)
    m_translatables = {
        { ui->headerLabel, "Contenu du fichier DSK (Ko utilisés/libres : %1/%2)" },
        { ui->btnAdd, "Ajouter fichier(s)" },
        { ui->btnExport, "Exporter fichier(s)" },
        { ui->btnRename, "Renommer fichier(s)" },
        { ui->btnDelete, "Supprimer fichier(s)" },
        { ui->importLabel, "Import :" },
        { ui->forceBin, "Forcer BINAIRE" },
        { ui->forceAscii, "Forcer ASCII" },
        { ui->userChoice, "Choix utilisateur" },
        { ui->btnViewSectors, "Voir secteurs" },
        { ui->exportLabel, "Export :" },
        { ui->expWithHeader, "Avec en-tête" },
        { ui->expWithoutHeader, "Sans en-tête" },
        { ui->btnViewDirectory, "Voir Directory" },
        { ui->btnViewFile, "Voir fichier" },
        { ui->btnCreate, "Créer DSK" },
        { ui->btnRead, "Lire DSK" },
        { ui->btnSave, "Sauver DSK" },
        { ui->btnSaveAs, "Sauver sous" },
        { ui->btnWriteA, "Ecriture vers A:" },
        { ui->btnReadA, "Lecture depuis A:" },
        { ui->btnFormat, "Formatter" },
    };

    // table behaviour
    m_table->setColumnCount(6);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int c = 1; c < 6; c++) m_table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(false);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->verticalHeader()->setVisible(false);

    setAcceptDrops(true);
    m_table->setAcceptDrops(false);
    m_table->viewport()->setAcceptDrops(false);
    m_pathEdit->setAcceptDrops(false);
    connect(m_table, &QWidget::customContextMenuRequested, this, &DskPanel::onContextMenu);
    connect(m_table, &QTableWidget::itemDoubleClicked, this, &DskPanel::onDoubleClick);

    connect(ui->btnAdd, &QPushButton::clicked, this, &DskPanel::onAddFiles);
    connect(ui->btnExport, &QPushButton::clicked, this, &DskPanel::onExportFiles);
    connect(ui->btnRename, &QPushButton::clicked, this, &DskPanel::onRenameFiles);
    connect(ui->btnDelete, &QPushButton::clicked, this, &DskPanel::onDeleteFiles);
    connect(ui->btnViewSectors, &QPushButton::clicked, this, &DskPanel::onViewSectors);
    connect(ui->btnViewDirectory, &QPushButton::clicked, this, &DskPanel::onViewDirectory);
    connect(ui->btnViewFile, &QPushButton::clicked, this, &DskPanel::onViewFile);
    connect(ui->btnCreate, &QPushButton::clicked, this, &DskPanel::onCreateDsk);
    connect(ui->btnRead, &QPushButton::clicked, this, &DskPanel::onReadDsk);
    connect(ui->btnSave, &QPushButton::clicked, this, &DskPanel::onSaveDsk);
    connect(ui->btnSaveAs, &QPushButton::clicked, this, &DskPanel::onSaveDskAs);
}

void DskPanel::setLanguage(int lang)
{
    m_lang = lang;
    retranslate();
}

void DskPanel::retranslate()
{
    QStringList headers = { "Nom Fichier", "User", "Lecture seule", "Caché", "Type", "Taille" };
    for (int i = 0; i < headers.size(); i++) {
        auto *it = m_table->horizontalHeaderItem(i);
        if (!it) m_table->setHorizontalHeaderItem(i, new QTableWidgetItem(tr2(headers[i])));
        else it->setText(tr2(headers[i]));
    }
    for (const auto &pair : m_translatables) {
        QString text = tr2(pair.second);
        if (auto *l = qobject_cast<QLabel *>(pair.first)) {
            if (pair.first == m_headerLabel) updateHeaderLabel();
            else l->setText(text);
        } else if (auto *b = qobject_cast<QAbstractButton *>(pair.first)) {
            b->setText(text);
        }
    }
}

void DskPanel::updateTitle()
{
    emit titleChanged();
}

void DskPanel::setCurrentDskPath(const QString &path)
{
    m_currentPath = path;
    m_pathEdit->setText(path);
    setDirty(false);
    updateTitle();
}

void DskPanel::updateHeaderLabel()
{
    if (!m_img.isValid()) {
        m_headerLabel->setText(tr2("Contenu du fichier DSK (Ko utilisés/libres : %1/%2)").arg(0).arg(0));
        return;
    }
    int totalKB = (m_img.tracks * qMax(1, (int)m_img.sides) * 9 * 512) / 1024;
    int used = 0;
    for (const auto &e : Dsk::catalog(m_img))
        used += (int)((e.sizeBytes + 1023) / 1024);
    int freeKB = totalKB - 2 - used;
    if (freeKB < 0) freeKB = 0;
    m_headerLabel->setText(tr2("Contenu du fichier DSK (Ko utilisés/libres : %1/%2)").arg(used).arg(freeKB));
}

void DskPanel::refreshCatalog()
{
    m_table->setRowCount(0);
    updateHeaderLabel();
    if (!m_img.isValid()) return;
    auto entries = Dsk::catalog(m_img);
    m_table->setRowCount(entries.size());
    QStringList headers = { "Nom Fichier", "User", "Lecture seule", "Caché", "Type", "Taille" };
    for (int i = 0; i < headers.size(); i++) m_table->setHorizontalHeaderItem(i, new QTableWidgetItem(tr2(headers[i])));
    for (int i = 0; i < entries.size(); i++) {
        const auto &e = entries[i];
        auto *nameItem = new QTableWidgetItem(e.filename);
        nameItem->setData(Qt::UserRole, i);
        nameItem->setData(Qt::UserRole + 1, e.user);
        m_table->setItem(i, 0, nameItem);
        auto *userItem = new QTableWidgetItem(QString::number(e.user));
        userItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 1, userItem);
        auto *roItem = new QTableWidgetItem(e.readOnly ? "X" : "");
        roItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 2, roItem);
        auto *hidItem = new QTableWidgetItem(e.hidden ? "X" : "");
        hidItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 3, hidItem);
        m_table->setItem(i, 4, new QTableWidgetItem(e.typeName));
        auto *sizeItem = new QTableWidgetItem(QString("%1 Ko").arg((e.sizeBytes + 1023) / 1024));
        sizeItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_table->setItem(i, 5, sizeItem);
        QString tip = QString("%1\nUser: %2\nTaille: %3 octets").arg(e.filename).arg(e.user).arg(e.sizeBytes);
        if (e.hasAmsdos) tip += QString("\nAMSDOS: type %1, load &%2, entry &%3")
                .arg(e.amsdosType)
                .arg(e.loadAddress, 4, 16, QChar('0'))
                .arg(e.entryAddress, 4, 16, QChar('0'));
        for (int c = 0; c < 6; c++) if (m_table->item(i, c)) m_table->item(i, c)->setToolTip(tip);
    }
}

QString DskPanel::currentDirForDialogs() const
{
    if (!m_currentPath.isEmpty()) return QFileInfo(m_currentPath).absolutePath();
    return QDir::homePath();
}

QVector<CatalogEntry> DskPanel::selectedEntries() const
{
    QVector<CatalogEntry> out;
    if (!m_img.isValid()) return out;
    auto all = Dsk::catalog(m_img);
    QSet<QString> keys;
    for (const auto &idx : m_table->selectionModel()->selectedRows()) {
        auto *it = m_table->item(idx.row(), 0);
        if (!it) continue;
        keys.insert(QString::number(it->data(Qt::UserRole + 1).toInt()) + ":" + it->text());
    }
    for (const auto &e : all) {
        if (keys.contains(QString::number(e.user) + ":" + e.filename)) out.push_back(e);
    }
    return out;
}

void DskPanel::removeButton(QPushButton *b)
{
    if (!b) return;
    if (m_fileRow) m_fileRow->removeWidget(b);
    if (m_diskRow) m_diskRow->removeWidget(b);
    if (m_pathRow) m_pathRow->removeWidget(b);
    b->hide();
}

bool DskPanel::confirmDiscard()
{
    if (!m_dirty) return true;
    auto r = QMessageBox::question(this, "ManageDsk",
                                  "Le disque a été modifié. Sauvegarder avant ?",
                                  QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                                  QMessageBox::Save);
    if (r == QMessageBox::Cancel) return false;
    if (r == QMessageBox::Discard) return true;
    if (r == QMessageBox::Save) {
        onSaveDsk();
        return !m_dirty; // annulé ou échec de sauvegarde -> ne pas fermer
    }
    return false;
}

void DskPanel::createNewDsk()
{
    int tracks = m_allowMoreThan42 ? 80 : 40;
    m_img = Dsk::createBlank(tracks, 1, false);
    setCurrentDskPath(QString());
    refreshCatalog();
    emit statusMessage(QString("Nouveau DSK DATA vierge créé (%1 pistes, 1 face).").arg(tracks));
}

void DskPanel::loadDsk(const QString &path, bool askDiscard)
{
    if (askDiscard && !confirmDiscard()) return;
    DskImage img = Dsk::load(path);
    if (!img.isValid()) {
        QMessageBox::critical(this, "Erreur",
            QString("Impossible de lire le DSK :\n%1").arg(img.lastError.isEmpty() ? path : img.lastError));
        return;
    }
    m_img = img;
    setCurrentDskPath(path);
    refreshCatalog();
    emit statusMessage(QString("Lu: %1 (%2 pistes, %3 face(s), %4)")
        .arg(QFileInfo(path).fileName()).arg(m_img.tracks).arg(m_img.sides)
        .arg(m_img.extended ? "EXTENDED" : "DSK"));
}

void DskPanel::onCreateDsk()
{
    if (!confirmDiscard()) return;
    if (m_img.isValid()) {
        auto r = QMessageBox::question(this, "Créer DSK", "Abandonner le disque courant et créer un DSK vierge ?",
                                       QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r != QMessageBox::Yes) return;
    }
    createNewDsk();
}

void DskPanel::onReadDsk()
{
    if (!confirmDiscard()) return;
    QString path = QFileDialog::getOpenFileName(this, "Ouvrir un DSK", currentDirForDialogs(),
                                                "DSK files (*.dsk *.DSK);;Tous les fichiers (*)");
    if (path.isEmpty()) return;
    loadDsk(path, false);
}

void DskPanel::onSaveDsk()
{
    if (!m_img.isValid()) { QMessageBox::warning(this, "Sauver DSK", "Aucun disque chargé."); return; }
    if (m_currentPath.isEmpty()) { onSaveDskAs(); return; }
    if (!Dsk::save(m_img, m_currentPath)) {
        QMessageBox::critical(this, "Sauver DSK", "Échec de sauvegarde du DSK.");
        return;
    }
    setDirty(false);
    emit titleChanged();
    emit statusMessage(QString("Sauvé: %1").arg(QFileInfo(m_currentPath).fileName()));
}

void DskPanel::onSaveDskAs()
{
    if (!m_img.isValid()) { QMessageBox::warning(this, "Sauver DSK", "Aucun disque chargé."); return; }
    QString path = QFileDialog::getSaveFileName(this, "Sauver le DSK sous", currentDirForDialogs(),
                                                "DSK files (*.dsk);;Tous les fichiers (*)");
    if (path.isEmpty()) return;
    if (!path.toLower().endsWith(".dsk")) path += ".dsk";
    if (!Dsk::save(m_img, path)) {
        QMessageBox::critical(this, "Sauver DSK", "Échec de sauvegarde du DSK.");
        return;
    }
    setCurrentDskPath(path);
    emit statusMessage(QString("Sauvé: %1").arg(QFileInfo(path).fileName()));
}

void DskPanel::onAddFiles()
{
    if (!m_img.isValid()) { QMessageBox::warning(this, "Ajouter", "Aucun disque chargé. Créez ou lisez un DSK d'abord."); return; }
    QStringList files = QFileDialog::getOpenFileNames(this, "Ajouter fichier(s) au DSK", currentDirForDialogs(),
                                                      "Tous les fichiers (*)");
    if (files.isEmpty()) return;
    QStringList errors;
    int ok = 0;
    for (const QString &f : files) {
        QString ams = QFileInfo(f).fileName();
        bool success = false;
        if (m_forceBin->isChecked()) {
            QFile in(f);
            uint16_t load = 0x4000, entry = 0x4000;
            if (in.open(QIODevice::ReadOnly)) {
                QByteArray head = in.read(128);
                if (Amsdos::isValid(head)) {
                    AmsdosHeader h = Amsdos::parse(head);
                    load = h.loadAddress; entry = h.entryAddress;
                }
            }
            success = Dsk::addFileWithHeader(m_img, f, ams, 2, load, entry, m_cleanHeaders);
        } else if (m_forceAscii->isChecked()) {
            success = Dsk::addFile(m_img, f, ams, true, m_cleanHeaders);
        } else {
            success = Dsk::addFile(m_img, f, ams, false, m_cleanHeaders);
        }
        if (!success) errors << QString("%1 : %2").arg(QFileInfo(f).fileName(), m_img.lastError);
        else ok++;
    }
    setDirty(true);
    refreshCatalog();
    emit titleChanged();
    emit statusMessage(QString("%1 fichier(s) ajouté(s).").arg(ok));
    if (!errors.isEmpty())
        QMessageBox::warning(this, "Ajouter", QString("Certains fichiers n'ont pas pu être ajoutés :\n%1").arg(errors.join("\n")));
}

void DskPanel::onExportFiles()
{
    if (!m_img.isValid()) return;
    auto entries = selectedEntries();
    if (entries.isEmpty()) { QMessageBox::information(this, "Exporter", "Sélectionnez un ou plusieurs fichiers à exporter."); return; }
    QString dir = QFileDialog::getExistingDirectory(this, "Exporter vers le dossier", currentDirForDialogs());
    if (dir.isEmpty()) return;
    QStringList errors;
    int ok = 0;
    for (const auto &e : entries) {
        QByteArray data = Dsk::readFileData(m_img, e);
        bool hasHdr = data.size() >= 128 && Amsdos::looksLikeHeader(data.left(128));
        if (hasHdr && !m_expWithHeader->isChecked()) {
            data = data.mid(128);
        } else if (hasHdr && m_cleanHeaders) {
            data = Amsdos::cleanHeader(data.left(128)) + data.mid(128);
        }
        QString outPath = QDir(dir).filePath(e.filename);
        QFile out(outPath);
        if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size()) {
            errors << e.filename;
        } else ok++;
        out.close();
    }
    emit statusMessage(QString("%1 fichier(s) exporté(s).").arg(ok));
    if (!errors.isEmpty()) QMessageBox::warning(this, "Exporter", "Échec pour :\n" + errors.join("\n"));
}

void DskPanel::onRenameFiles()
{
    if (!m_img.isValid()) return;
    auto entries = selectedEntries();
    if (entries.isEmpty()) { QMessageBox::information(this, "Renommer", "Sélectionnez un ou plusieurs fichiers à renommer."); return; }
    for (const auto &e : entries) {
        QDialog dlg(this);
        dlg.setWindowTitle(QString("Renommer %1").arg(e.filename));
        auto *form = new QFormLayout(&dlg);
        auto *nameEdit = new QLineEdit(e.filename);
        auto *userEdit = new QLineEdit(QString::number(e.user));
        form->addRow("Nom (8.3) :", nameEdit);
        form->addRow("User (0-15) :", userEdit);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        if (dlg.exec() != QDialog::Accepted) continue;
        bool okUser = false;
        int u = userEdit->text().trimmed().toInt(&okUser);
        if (!okUser || u < 0 || u > 15) { QMessageBox::warning(this, "Renommer", "User doit être entre 0 et 15."); continue; }
        if (!Dsk::updateEntryNameUser(m_img, e, nameEdit->text().trimmed(), (uint8_t)u))
            QMessageBox::warning(this, "Renommer", QString("Échec pour %1 : %2").arg(e.filename, m_img.lastError));
        else
            setDirty(true);
    }
    refreshCatalog();
    emit titleChanged();
}

void DskPanel::onDeleteFiles()
{
    if (!m_img.isValid()) return;
    auto entries = selectedEntries();
    if (entries.isEmpty()) { QMessageBox::information(this, "Supprimer", "Sélectionnez un ou plusieurs fichiers à supprimer."); return; }
    for (const auto &e : entries) {
        auto r = QMessageBox::question(this, "Supprimer",
                    QString("Supprimer '%1' (user %2) ?").arg(e.filename).arg(e.user),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r != QMessageBox::Yes) continue;
        if (!Dsk::deleteFile(m_img, e))
            QMessageBox::warning(this, "Supprimer", QString("Échec pour %1 : %2").arg(e.filename, m_img.lastError));
        else
            setDirty(true);
    }
    refreshCatalog();
    emit titleChanged();
}

void DskPanel::onViewFile()
{
    if (!m_img.isValid()) { QMessageBox::information(this, "Voir fichier", "Aucun disque chargé."); return; }
    auto entries = selectedEntries();
    if (entries.isEmpty()) { QMessageBox::information(this, "Voir fichier", "Sélectionnez un fichier."); return; }
    const CatalogEntry &e = entries.first();
    QByteArray data = Dsk::readFileData(m_img, e);
    FileViewerDialog dlg(data, e.filename, e.loadAddress, this);
    dlg.exec();
}

void DskPanel::onViewDirectory()
{
    if (!m_img.isValid()) { QMessageBox::information(this, "Voir Directory", "Aucun disque chargé."); return; }
    DirectoryDialog dlg(m_img, this);
    dlg.exec();
}

void DskPanel::onViewSectors()
{
    if (!m_img.isValid()) { QMessageBox::information(this, "Voir secteurs", "Aucun disque chargé."); return; }
    SectorDialog dlg(m_img, this);
    dlg.exec();
}

void DskPanel::onContextMenu(const QPoint &pos)
{
    auto *item = m_table->itemAt(pos);
    if (!item) return;
    m_table->selectRow(item->row());
    QMenu menu(this);
    QAction *info = menu.addAction("Informations / Modifier...");
    QAction *view = menu.addAction("Voir fichier...");
    menu.addSeparator();
    QAction *exp = menu.addAction("Exporter...");
    QAction *ren = menu.addAction("Renommer...");
    QAction *del = menu.addAction("Supprimer");
    QAction *chosen = menu.exec(m_table->viewport()->mapToGlobal(pos));
    if (chosen == info) onDoubleClick(item);
    else if (chosen == view) onViewFile();
    else if (chosen == exp) onExportFiles();
    else if (chosen == ren) onRenameFiles();
    else if (chosen == del) onDeleteFiles();
}

void DskPanel::onDoubleClick(QTableWidgetItem *item)
{
    if (!item || !m_img.isValid()) return;
    auto entries = selectedEntries();
    if (entries.isEmpty()) return;
    FileInfoDialog dlg(m_img, entries.first(), m_cleanHeaders, this);
    if (dlg.exec() == QDialog::Accepted && dlg.applied()) {
        setDirty(true);
        refreshCatalog();
        emit titleChanged();
    }
}

void DskPanel::dragEnterEvent(QDragEnterEvent *event)
{
    if (!dskUrlsFromMime(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
        emit statusMessage("Déposez pour ouvrir le DSK dans ce panneau.");
        return;
    }
    event->ignore();
}

void DskPanel::dropEvent(QDropEvent *event)
{
    QStringList files = dskUrlsFromMime(event->mimeData());
    if (files.isEmpty()) { event->ignore(); return; }
    event->acceptProposedAction();
    loadDsk(files.first(), true); // demande confirmation si ce panneau a été modifié
}
