#pragma once
#include <QWidget>
#include <QHBoxLayout>
#include <QPushButton>
#include <QVector>
#include <QPair>
#include "dsk.h"

class QTableWidget;
class QTableWidgetItem;
class QLabel;
class QCheckBox;
class QPushButton;
class QLineEdit;
class QRadioButton;
class QHBoxLayout;
class QVBoxLayout;
class QDragEnterEvent;
class QDropEvent;

namespace Ui { class DskPanel; }

// One complete DSK management panel (catalog, file operations, disk operations).
// Used once in normal mode and twice side by side in "Utiliser deux fenêtres" mode.
class DskPanel : public QWidget {
    Q_OBJECT
public:
    explicit DskPanel(QWidget *parent = nullptr);
    ~DskPanel() override;

    void loadDsk(const QString &path, bool askDiscard = true);
    void createNewDsk();

    DskImage &image() { return m_img; }
    const DskImage &image() const { return m_img; }
    void setImage(const DskImage &img) { m_img = img; refreshCatalog(); }
    QString currentPath() const { return m_currentPath; }
    void setCurrentDskPath(const QString &path); // resets dirty state
    bool isDirty() const { return m_dirty; }
    void setDirty(bool d) { m_dirty = d; emit dirtyChanged(m_dirty); }
    bool confirmDiscard();

    QVector<CatalogEntry> selectedEntries() const;
    void refreshCatalog();

    void setLanguage(int lang);
    void setCleanHeaders(bool on) { m_cleanHeaders = on; }
    void setAllowMoreThan42(bool on) { m_allowMoreThan42 = on; }
    bool cleanHeaders() const { return m_cleanHeaders; }

    // Dual-pane extra buttons injection.
    void addTrailingFileButton(QPushButton *b) { m_fileRow->addWidget(b); b->show(); }
    void addLeadingFileButton(QPushButton *b) { m_fileRow->insertWidget(0, b); b->show(); }
    void addTrailingDiskButton(QPushButton *b) { m_diskRow->addWidget(b); b->show(); }
    void addTrailingPathButton(QPushButton *b) { m_pathRow->addWidget(b); b->show(); }
    void removeButton(QPushButton *b); // remove an injected button from its layout (without deleting)

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

signals:
    void statusMessage(const QString &msg);
    void titleChanged();
    void dirtyChanged(bool dirty);

private:
    void buildUi();
    QString tr2(const QString &fr) const;
    void retranslate();
    void updateHeaderLabel();
    void updateTitle();
    QString currentDirForDialogs() const;

    void onCreateDsk();
    void onReadDsk();
    void onSaveDsk();
    void onSaveDskAs();
    void onAddFiles();
    void onExportFiles();
    void onRenameFiles();
    void onDeleteFiles();
    void onViewFile();
    void onViewDirectory();
    void onViewSectors();
    void onContextMenu(const QPoint &pos);
    void onDoubleClick(QTableWidgetItem *item);

    Ui::DskPanel *ui = nullptr;
    DskImage m_img;
    QString m_currentPath;
    bool m_dirty = false;
    bool m_cleanHeaders = true;
    bool m_allowMoreThan42 = false;
    int m_lang = 0;

    QTableWidget *m_table = nullptr;
    QLabel *m_headerLabel = nullptr;
    QRadioButton *m_forceBin = nullptr;
    QRadioButton *m_forceAscii = nullptr;
    QRadioButton *m_userChoice = nullptr;
    QRadioButton *m_expWithHeader = nullptr;
    QRadioButton *m_expWithoutHeader = nullptr;
    QLineEdit *m_pathEdit = nullptr;

    QHBoxLayout *m_fileRow = nullptr;
    QHBoxLayout *m_diskRow = nullptr;
    QHBoxLayout *m_pathRow = nullptr;

    QVector<QPair<QWidget *, QString>> m_translatables;
};
