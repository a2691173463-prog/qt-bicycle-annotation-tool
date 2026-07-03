#ifndef CATEGORYDIALOG_H
#define CATEGORYDIALOG_H

#include <QDialog>

class QListWidget;
class QPushButton;
class QLineEdit;

class CategoryDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CategoryDialog(QWidget *parent = nullptr);

private slots:
    void onAdd();
    void onRemove();
    void onRename();
    void onSelectionChanged();

private:
    void refreshList();

    QListWidget *m_listWidget = nullptr;
    QPushButton *m_addBtn = nullptr;
    QPushButton *m_removeBtn = nullptr;
    QPushButton *m_renameBtn = nullptr;
    QPushButton *m_closeBtn = nullptr;
};

#endif // CATEGORYDIALOG_H
