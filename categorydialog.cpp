#include "categorydialog.h"

#include "categorymanager.h"

#include <QInputDialog>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

CategoryDialog::CategoryDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("类别管理"));
    setMinimumSize(400, 300);
    setModal(true);

    m_listWidget = new QListWidget(this);

    m_addBtn = new QPushButton(QStringLiteral("添加类别"), this);
    m_removeBtn = new QPushButton(QStringLiteral("删除类别"), this);
    m_renameBtn = new QPushButton(QStringLiteral("重命名"), this);
    m_closeBtn = new QPushButton(QStringLiteral("关闭"), this);

    m_removeBtn->setEnabled(false);
    m_renameBtn->setEnabled(false);

    auto *btnLayout = new QVBoxLayout;
    btnLayout->addWidget(m_addBtn);
    btnLayout->addWidget(m_removeBtn);
    btnLayout->addWidget(m_renameBtn);
    btnLayout->addStretch();
    btnLayout->addWidget(m_closeBtn);

    auto *mainLayout = new QVBoxLayout(this);
    auto *hLayout = new QHBoxLayout;
    hLayout->addWidget(m_listWidget, 1);
    hLayout->addLayout(btnLayout);
    mainLayout->addLayout(hLayout);

    connect(m_listWidget, &QListWidget::itemSelectionChanged,
            this, &CategoryDialog::onSelectionChanged);
    connect(m_addBtn, &QPushButton::clicked, this, &CategoryDialog::onAdd);
    connect(m_removeBtn, &QPushButton::clicked, this, &CategoryDialog::onRemove);
    connect(m_renameBtn, &QPushButton::clicked, this, &CategoryDialog::onRename);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::accept);

    refreshList();
}

void CategoryDialog::refreshList()
{
    m_listWidget->clear();
    const auto cats = CategoryManager::instance().allCategories();
    for (auto it = cats.constBegin(); it != cats.constEnd(); ++it) {
        const QString label = QStringLiteral("[%1] %2").arg(it.key()).arg(it.value());
        m_listWidget->addItem(label);
    }
}

void CategoryDialog::onAdd()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this,
        QStringLiteral("添加类别"),
        QStringLiteral("请输入类别名称："),
        QLineEdit::Normal,
        QString(), &ok);
    if (!ok || name.isEmpty()) {
        return;
    }
    if (CategoryManager::instance().id(name) >= 0) {
        QMessageBox::warning(this, QStringLiteral("错误"), QStringLiteral("类别已存在！"));
        return;
    }
    if (CategoryManager::instance().addCategory(name)) {
        refreshList();
    } else {
        QMessageBox::warning(this, QStringLiteral("错误"), QStringLiteral("添加失败！"));
    }
}

void CategoryDialog::onRemove()
{
    const int row = m_listWidget->currentRow();
    if (row < 0) return;
    const QString itemText = m_listWidget->item(row)->text();
    // extract id from "[id] name"
    const int id = itemText.mid(1, itemText.indexOf(QStringLiteral("]")) - 1).toInt();
    if (id == 0) {
        QMessageBox::warning(this, QStringLiteral("错误"), QStringLiteral("默认类别 bicycle 不可删除！"));
        return;
    }
    if (QMessageBox::question(this,
            QStringLiteral("确认删除"),
            QStringLiteral("确定要删除该类别吗？")) == QMessageBox::Yes) {
        CategoryManager::instance().removeCategory(id);
        refreshList();
    }
}

void CategoryDialog::onRename()
{
    const int row = m_listWidget->currentRow();
    if (row < 0) return;
    const QString itemText = m_listWidget->item(row)->text();
    const int id = itemText.mid(1, itemText.indexOf(QStringLiteral("]")) - 1).toInt();
    const QString currentName = CategoryManager::instance().name(id);

    bool ok = false;
    const QString newName = QInputDialog::getText(this,
        QStringLiteral("重命名类别"),
        QStringLiteral("请输入新类别名称："),
        QLineEdit::Normal,
        currentName, &ok);
    if (!ok || newName.isEmpty() || newName == currentName) {
        return;
    }
    if (CategoryManager::instance().renameCategory(id, newName)) {
        refreshList();
    }
}

void CategoryDialog::onSelectionChanged()
{
    const bool hasSelection = m_listWidget->currentRow() >= 0;
    m_removeBtn->setEnabled(hasSelection);
    m_renameBtn->setEnabled(hasSelection);

    // disable remove for id=0
    if (hasSelection) {
        const QString itemText = m_listWidget->item(m_listWidget->currentRow())->text();
        const int id = itemText.mid(1, itemText.indexOf(QStringLiteral("]")) - 1).toInt();
        m_removeBtn->setEnabled(id != 0);
    }
}
