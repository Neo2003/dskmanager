#include "mainwindow.h"
#include "dskpanel.h"
#include "amsdos.h"
#include "translation.h"
#include "dragdrop.h"
#include "ui_mainwindow.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>
#include <QMap>
#include <QSet>
#include <QTimer>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    ui = new Ui::MainWindow;
    ui->setupUi(this);
    buildUi();
    updateWindowTitle();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::buildUi()
{
    // Layout and global widgets come from mainwindow.ui (editable in Qt Designer).
    m_panesLayout = ui->panesLayout;
    m_left = ui->leftPanel;
    m_right = ui->rightPanel;
    m_moreThan42 = ui->moreThan42;
    m_twoWindows = ui->twoWindows;
    m_cleanHeaders = ui->cleanHeaders;

    // right panel is created hidden by the .ui file; make sure signals are wired once
    m_right->hide();
    m_right->setLanguage(m_lang);
    m_right->setCleanHeaders(m_cleanHeaders->isChecked());
    m_right->setAllowMoreThan42(m_moreThan42->isChecked());
    m_left->setCleanHeaders(m_cleanHeaders->isChecked());
    m_left->setAllowMoreThan42(m_moreThan42->isChecked());

    auto connectPanel = [this](DskPanel *p) {
        connect(p, &DskPanel::statusMessage, this, [this](const QString &s) { statusBar()->showMessage(s); });
        connect(p, &DskPanel::titleChanged, this, &MainWindow::updateWindowTitle);
        connect(p, &DskPanel::dirtyChanged, this, [this](bool) { updateWindowTitle(); });
    };
    connectPanel(m_left);
    connectPanel(m_right);

    connect(ui->flagFr, &QToolButton::clicked, this, [this]() { setLanguage(0); });
    connect(ui->flagEn, &QToolButton::clicked, this, [this]() { setLanguage(1); });
    connect(ui->flagEs, &QToolButton::clicked, this, [this]() { setLanguage(2); });

    connect(m_twoWindows, &QCheckBox::toggled, this, &MainWindow::onTwoWindowsToggled);
    connect(m_moreThan42, &QCheckBox::toggled, this, [this](bool on) {
        m_left->setAllowMoreThan42(on);
        if (m_right) m_right->setAllowMoreThan42(on);
    });
    connect(m_cleanHeaders, &QCheckBox::toggled, this, [this](bool on) {
        m_left->setCleanHeaders(on);
        if (m_right) m_right->setCleanHeaders(on);
    });

    setAcceptDrops(true);
    statusBar()->showMessage("Astuce : déposez un fichier .dsk sur la fenêtre pour l'ouvrir.");
    m_singleWidth = width();
}

void MainWindow::setLanguage(int lang)
{
    m_lang = lang;
    retranslate();
}

void MainWindow::retranslate()
{
    if (m_moreThan42) m_moreThan42->setText(mdsTr(m_lang, "Permettre plus de 42 pistes"));
    if (m_twoWindows) m_twoWindows->setText(mdsTr(m_lang, "Utiliser deux fenêtres"));
    if (m_cleanHeaders) m_cleanHeaders->setText(mdsTr(m_lang, "Nettoyage automatique des en-têtes au format AMSDOS"));
    if (m_btnCopyTo) m_btnCopyTo->setText(mdsTr(m_lang, "Copier =>"));
    if (m_btnCopyFrom) m_btnCopyFrom->setText(mdsTr(m_lang, "Copier <="));
    if (m_btnSwap) m_btnSwap->setText(mdsTr(m_lang, "Echanger"));
    if (m_btnCompare) m_btnCompare->setText(mdsTr(m_lang, "Comparer"));
    if (m_left) m_left->setLanguage(m_lang);
    if (m_right) m_right->setLanguage(m_lang);
}

void MainWindow::updateWindowTitle()
{
    if (!m_left) return;
    auto nameFor = [](DskPanel *p) {
        QString name = p->currentPath().isEmpty() ? QString("(untitled)") : QFileInfo(p->currentPath()).fileName();
        return name + (p->isDirty() ? " *" : "");
    };
    QString title = QString("ManageDsk Qt v0.20 - %1").arg(nameFor(m_left));
    if (m_dual && m_right)
        title += QString("  |  %1").arg(nameFor(m_right));
    setWindowTitle(title);
}

void MainWindow::loadDsk(const QString &path)
{
    m_left->loadDsk(path, false);
}

void MainWindow::createNewDsk()
{
    m_left->createNewDsk();
}

void MainWindow::setTwoWindows(bool on)
{
    if (m_twoWindows) m_twoWindows->setChecked(on);
    else onTwoWindowsToggled(on);
}

void MainWindow::ensureDualButtons()
{
    if (!m_btnCopyTo) {
        m_btnCopyTo = new QPushButton(mdsTr(m_lang, "Copier =>"), this);
        connect(m_btnCopyTo, &QPushButton::clicked, this, &MainWindow::copyLeftToRight);
    }
    if (!m_btnCopyFrom) {
        m_btnCopyFrom = new QPushButton(mdsTr(m_lang, "Copier <="), this);
        connect(m_btnCopyFrom, &QPushButton::clicked, this, &MainWindow::copyRightToLeft);
    }
    if (!m_btnSwap) {
        m_btnSwap = new QPushButton(mdsTr(m_lang, "Echanger"), this);
        connect(m_btnSwap, &QPushButton::clicked, this, &MainWindow::swapDisks);
    }
    if (!m_btnCompare) {
        m_btnCompare = new QPushButton(mdsTr(m_lang, "Comparer"), this);
        connect(m_btnCompare, &QPushButton::clicked, this, &MainWindow::compareDisks);
    }
}

void MainWindow::onTwoWindowsToggled(bool on)
{
    if (on == m_dual) return;
    if (on) {
        m_singleWidth = width();
        ensureDualButtons();
        if (m_panesLayout->indexOf(m_right) < 0)
            m_panesLayout->addWidget(m_right, 1);
        m_right->show();
        m_left->addTrailingFileButton(m_btnCopyTo);
        m_right->addLeadingFileButton(m_btnCopyFrom);
        m_left->addTrailingDiskButton(m_btnSwap);
        m_left->addTrailingPathButton(m_btnCompare);
        m_dual = true;
        centralWidget()->layout()->activate();
        resize(m_singleWidth * 2, height());
        QTimer::singleShot(0, this, [this]() { if (m_dual) resize(m_singleWidth * 2, height()); });
        updateWindowTitle();
    } else {
        if (m_right && m_right->isDirty()) {
            if (!m_right->confirmDiscard()) {
                QSignalBlocker blocker(m_twoWindows);
                m_twoWindows->setChecked(true);
                return;
            }
        }
        if (m_right) {
            m_left->removeButton(m_btnCopyTo);
            m_right->removeButton(m_btnCopyFrom);
            m_left->removeButton(m_btnSwap);
            m_left->removeButton(m_btnCompare);
            m_panesLayout->removeWidget(m_right);
            m_right->hide();
        }
        m_dual = false;
        centralWidget()->layout()->activate();
        resize(m_singleWidth, height());
        QTimer::singleShot(0, this, [this]() { if (!m_dual) resize(m_singleWidth, height()); });
        updateWindowTitle();
    }
}

void MainWindow::copyBetween(DskPanel *from, DskPanel *to)
{
    if (!from || !to) return;
    if (!from->image().isValid() || !to->image().isValid()) {
        QMessageBox::warning(this, "Copier", "Chargez un DSK dans les deux panneaux.");
        return;
    }
    auto entries = from->selectedEntries();
    if (entries.isEmpty()) {
        QMessageBox::information(this, "Copier", "Sélectionnez un ou plusieurs fichiers à copier.");
        return;
    }
    QStringList errors;
    int copied = 0;
    for (const auto &e : entries) {
        QByteArray data = Dsk::readFileData(from->image(), e);
        // replace existing file with same name+user if user agrees
        CatalogEntry existing;
        bool exists = false;
        for (const auto &te : Dsk::catalog(to->image())) {
            if (te.filename == e.filename && te.user == e.user) { existing = te; exists = true; break; }
        }
        if (exists) {
            auto r = QMessageBox::question(this, "Copier",
                QString("'%1' existe déjà dans le disque cible. Remplacer ?").arg(e.filename),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (r != QMessageBox::Yes) continue;
            if (!Dsk::deleteFile(to->image(), existing)) {
                errors << e.filename + " : " + to->image().lastError;
                continue;
            }
        }
        if (!Dsk::writeFileData(to->image(), e.filename, e.user, data)) {
            errors << e.filename + " : " + to->image().lastError;
            continue;
        }
        copied++;
    }
    if (copied > 0) {
        to->setDirty(true);
        to->refreshCatalog();
        updateWindowTitle();
    }
    statusBar()->showMessage(QString("%1 fichier(s) copié(s).").arg(copied));
    if (!errors.isEmpty())
        QMessageBox::warning(this, "Copier", "Échec pour :\n" + errors.join("\n"));
}

void MainWindow::swapDisks()
{
    if (!m_right) return;
    DskImage li = m_left->image();
    QString lp = m_left->currentPath();
    bool ld = m_left->isDirty();
    DskImage ri = m_right->image();
    QString rp = m_right->currentPath();
    bool rd = m_right->isDirty();

    m_left->setImage(ri);
    m_left->setCurrentDskPath(rp);
    m_left->setDirty(rd);
    m_left->refreshCatalog();

    m_right->setImage(li);
    m_right->setCurrentDskPath(lp);
    m_right->setDirty(ld);
    m_right->refreshCatalog();

    updateWindowTitle();
    statusBar()->showMessage("Disques échangés entre les deux panneaux.");
}

void MainWindow::compareDisks()
{
    if (!m_right) return;
    auto left = Dsk::catalog(m_left->image());
    auto right = Dsk::catalog(m_right->image());
    QMap<QString, CatalogEntry> lm, rm;
    for (const auto &e : left) lm.insert(QString::number(e.user) + ":" + e.filename, e);
    for (const auto &e : right) rm.insert(QString::number(e.user) + ":" + e.filename, e);
    QStringList diffs;
    for (auto it = lm.begin(); it != lm.end(); ++it) {
        if (!rm.contains(it.key()))
            diffs << QString("- %1 (user %2) : présent à gauche seulement").arg(it->filename).arg((int)it->user);
        else if (rm[it.key()].sizeBytes != it->sizeBytes)
            diffs << QString("~ %1 (user %2) : %3 octets à gauche, %4 à droite")
                     .arg(it->filename).arg((int)it->user).arg(it->sizeBytes).arg(rm[it.key()].sizeBytes);
    }
    for (auto it = rm.begin(); it != rm.end(); ++it) {
        if (!lm.contains(it.key()))
            diffs << QString("+ %1 (user %2) : présent à droite seulement").arg(it->filename).arg((int)it->user);
    }
    QString text = diffs.isEmpty()
        ? QString("Les deux disques contiennent les mêmes fichiers.")
        : diffs.join("\n");
    QMessageBox::information(this, "Comparer", text);
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (!dskUrlsFromMime(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    QStringList files = dskUrlsFromMime(event->mimeData());
    if (files.isEmpty()) { event->ignore(); return; }
    event->acceptProposedAction();
    if (!m_left->confirmDiscard()) return;
    m_left->loadDsk(files.first(), false);
    updateWindowTitle();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!m_left->confirmDiscard()) { event->ignore(); return; }
    if (m_right && m_right->isDirty()) {
        if (!m_right->confirmDiscard()) { event->ignore(); return; }
    }
    event->accept();
}
