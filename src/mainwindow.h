#pragma once
#include <QMainWindow>
#include <QVector>
#include <QPair>
#include "dsk.h"

class QCheckBox;
class QHBoxLayout;
class QPushButton;
class QDragEnterEvent;
class QDropEvent;
class DskPanel;

namespace Ui { class MainWindow; }

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void loadDsk(const QString &path);
    void createNewDsk();
    void setTwoWindows(bool on);

    DskPanel *leftPanel() const { return m_left; }
    DskPanel *rightPanel() const { return m_right; }

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void buildUi();
    void setLanguage(int lang);
    void retranslate();
    void updateWindowTitle();
    void onTwoWindowsToggled(bool on);
    void ensureDualButtons();
    void copyLeftToRight() { copyBetween(m_left, m_right); }
    void copyRightToLeft() { copyBetween(m_right, m_left); }
    void copyBetween(DskPanel *from, DskPanel *to);
    void swapDisks();
    void compareDisks();

    Ui::MainWindow *ui = nullptr;
    DskPanel *m_left = nullptr;
    DskPanel *m_right = nullptr;
    bool m_dual = false;
    int m_lang = 0;
    int m_singleWidth = 780;

    QHBoxLayout *m_panesLayout = nullptr;
    QCheckBox *m_moreThan42 = nullptr;
    QCheckBox *m_twoWindows = nullptr;
    QCheckBox *m_cleanHeaders = nullptr;

    QPushButton *m_btnCopyTo = nullptr;
    QPushButton *m_btnCopyFrom = nullptr;
    QPushButton *m_btnSwap = nullptr;
    QPushButton *m_btnCompare = nullptr;
};
