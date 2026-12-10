#include "task_dialog.hpp"

#include "../../controller/task_controller.hpp"
#include "../common/task_format.hpp"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QStringList>
#include <QPushButton>
#include <QVBoxLayout>

TaskDialog::TaskDialog(QWidget *parent) : QDialog(parent)
{
    setModal(true);
    setMinimumWidth(520);

    titleEdit_ = new QLineEdit;
    titleEdit_->setMaxLength(120);
    titleEdit_->setPlaceholderText(QStringLiteral("Ex.: Lavar a louça"));

    // Atalhos com afazeres comuns da casa (só aparecem ao criar).
    suggestions_ = new QWidget;
    auto *suggestionsLayout = new QGridLayout(suggestions_);
    suggestionsLayout->setContentsMargins(0, 0, 0, 0);
    suggestionsLayout->setSpacing(6);
    const QStringList chores = {
        QStringLiteral("Lavar a louça"), QStringLiteral("Tirar o lixo"),
        QStringLiteral("Lavar roupa"),   QStringLiteral("Varrer a casa"),
        QStringLiteral("Fazer compras"), QStringLiteral("Pagar contas"),
    };
    for (int i = 0; i < chores.size(); ++i) {
        auto *chip = new QPushButton(chores.at(i));
        chip->setObjectName("suggestion");
        chip->setCursor(Qt::PointingHandCursor);
        connect(chip, &QPushButton::clicked, this, [this, text = chores.at(i)]() {
            titleEdit_->setText(text);
            titleEdit_->setFocus();
        });
        suggestionsLayout->addWidget(chip, i / 3, i % 3);
    }
    suggestionsLayout->setColumnStretch(3, 1);

    descriptionEdit_ = new QPlainTextEdit;
    descriptionEdit_->setPlaceholderText(QStringLiteral("Detalhes (opcional)"));
    descriptionEdit_->setFixedHeight(80);

    // Prioridade: quatro botões coloridos.
    priorityGroup_ = new QButtonGroup(this);
    priorityGroup_->setExclusive(true);
    auto *priorityRow = new QHBoxLayout;
    priorityRow->setSpacing(8);
    for (task::Priority priority : {task::Priority::Low, task::Priority::Medium,
                                    task::Priority::High, task::Priority::Critical}) {
        const int value = static_cast<int>(priority);
        auto *button = new QPushButton(task_format::priorityText(priority));
        button->setObjectName("prioChip");
        button->setProperty("prio", QString::number(value));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        priorityGroup_->addButton(button, value);
        priorityRow->addWidget(button);
    }
    priorityRow->addStretch();
    priorityGroup_->button(static_cast<int>(task::Priority::Medium))->setChecked(true);

    deadlineCheck_ = new QCheckBox(QStringLiteral("Prazo"));
    deadlineEdit_ = new QDateTimeEdit(QDateTime::currentDateTime().addDays(1));
    deadlineEdit_->setDisplayFormat(QStringLiteral("dd/MM/yyyy HH:mm"));
    deadlineEdit_->setCalendarPopup(true);
    deadlineEdit_->setEnabled(false);
    connect(deadlineCheck_, &QCheckBox::toggled, deadlineEdit_, &QWidget::setEnabled);

    prerequisiteList_ = new QListWidget;
    prerequisiteList_->setFixedHeight(84);

    errorLabel_ = new QLabel;
    errorLabel_->setObjectName("formError");
    errorLabel_->hide();

    auto *form = new QFormLayout;
    form_ = form;
    form->setLabelAlignment(Qt::AlignRight);
    form->setSpacing(12);
    form->addRow(QStringLiteral("Tarefa"), titleEdit_);
    form->addRow(QString(), suggestions_);
    form->addRow(QStringLiteral("Detalhes"), descriptionEdit_);
    form->addRow(QStringLiteral("Prioridade"), priorityRow);
    form->addRow(deadlineCheck_, deadlineEdit_);
    form->addRow(QStringLiteral("Só depois de"), prerequisiteList_);
    form->setRowVisible(prerequisiteList_, false);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Save)->setText(QStringLiteral("Salvar"));
    buttons->button(QDialogButtonBox::Save)->setObjectName("primaryButton");
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Cancelar"));
    buttons->button(QDialogButtonBox::Cancel)->setObjectName("secondaryButton");
    connect(buttons, &QDialogButtonBox::accepted, this, &TaskDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 20);
    layout->setSpacing(14);
    layout->addLayout(form);
    layout->addWidget(errorLabel_);
    layout->addWidget(buttons);

    titleEdit_->setFocus();
}

void TaskDialog::setTask(const task::Task &task)
{
    suggestions_->hide();

    titleEdit_->setText(QString::fromStdString(task.title()));
    descriptionEdit_->setPlainText(QString::fromStdString(task.description()));
    if (QAbstractButton *button = priorityGroup_->button(static_cast<int>(task.priority())))
        button->setChecked(true);

    if (task.deadline()) {
        deadlineEdit_->setDateTime(TaskController::toQDateTime(*task.deadline()));
        deadlineCheck_->setChecked(true);
    } else {
        deadlineCheck_->setChecked(false);
    }
}

void TaskDialog::setPrerequisiteChoices(const std::vector<task::Task> &choices,
                                        const QStringList &selectedIds)
{
    prerequisiteList_->clear();
    for (const task::Task &task : choices) {
        const QString id = QString::fromStdString(task.id().value());
        auto *item = new QListWidgetItem(QString::fromStdString(task.title()), prerequisiteList_);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(selectedIds.contains(id) ? Qt::Checked : Qt::Unchecked);
        item->setData(Qt::UserRole, id);
    }
    form_->setRowVisible(prerequisiteList_, prerequisiteList_->count() > 0);
}

QStringList TaskDialog::prerequisites() const
{
    QStringList ids;
    for (int i = 0; i < prerequisiteList_->count(); ++i) {
        const QListWidgetItem *item = prerequisiteList_->item(i);
        if (item->checkState() == Qt::Checked)
            ids << item->data(Qt::UserRole).toString();
    }
    return ids;
}

QString TaskDialog::title() const
{
    return titleEdit_->text().trimmed();
}

QString TaskDialog::description() const
{
    return descriptionEdit_->toPlainText().trimmed();
}

task::Priority TaskDialog::priority() const
{
    return static_cast<task::Priority>(priorityGroup_->checkedId());
}

std::optional<QDateTime> TaskDialog::deadline() const
{
    if (!deadlineCheck_->isChecked())
        return std::nullopt;
    return deadlineEdit_->dateTime();
}

void TaskDialog::accept()
{
    if (title().isEmpty()) {
        errorLabel_->setText(QStringLiteral("Informe o nome da tarefa."));
        errorLabel_->show();
        titleEdit_->setFocus();
        return;
    }
    QDialog::accept();
}
