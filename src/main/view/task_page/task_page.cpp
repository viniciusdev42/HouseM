#include "task_page.hpp"

#include "../../controller/task_controller.hpp"
#include "../common/task_format.hpp"
#include "../dialogs/task_dialog.hpp"

#include <algorithm>
#include <vector>

#include <QAbstractButton>
#include <QButtonGroup>
#include <QComboBox>
#include <QCompleter>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QStringListModel>
#include <QVBoxLayout>

namespace {

constexpr int kDescriptionPreview = 110;

QString statusFilterText(int filter)
{
    switch (filter) {
    case 0: return QStringLiteral("Todas");
    case 1: return QStringLiteral("Pendentes");
    case 2: return QStringLiteral("Em andamento");
    case 3: return QStringLiteral("Concluídas");
    case 4: return QStringLiteral("Atrasadas");
    }
    return {};
}

void clearLayout(QLayout *layout)
{
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
}

QPushButton *rowButton(const QString &text, bool danger = false, bool accent = false)
{
    auto *button = new QPushButton(text);
    button->setObjectName("rowButton");
    button->setProperty("danger", danger);
    button->setProperty("accent", accent);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

} // namespace

TaskPage::TaskPage(TaskController *controller, QWidget *parent)
    : QWidget(parent), controller_(controller)
{
    buildUi();

    // A lista se redesenha sempre que o controller avisa que algo mudou.
    // A conexão enfileirada evita destruir um botão dentro do próprio clique.
    connect(controller_, &TaskController::tasksChanged, this, &TaskPage::refresh,
            Qt::QueuedConnection);
    refresh();
}

void TaskPage::buildUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(26, 22, 26, 18);
    layout->setSpacing(14);

    // --------------- Busca, ordenação, prazo e nova tarefa ----------------
    searchEdit_ = new QLineEdit;
    searchEdit_->setPlaceholderText(QStringLiteral("Buscar tarefa..."));
    searchEdit_->setClearButtonEnabled(true);
    connect(searchEdit_, &QLineEdit::textChanged, this, &TaskPage::refresh);

    // Autocompletar da busca: as sugestões vêm da Trie (via controller).
    completerModel_ = new QStringListModel(this);
    completer_ = new QCompleter(completerModel_, this);
    completer_->setCaseSensitivity(Qt::CaseInsensitive);
    completer_->setFilterMode(Qt::MatchStartsWith);
    completer_->setCompletionMode(QCompleter::PopupCompletion);
    searchEdit_->setCompleter(completer_);
    connect(searchEdit_, &QLineEdit::textEdited, this, &TaskPage::updateSuggestions);

    sortBox_ = new QComboBox;
    sortBox_->addItem(QStringLiteral("Por prioridade"), static_cast<int>(TaskController::ByPriority));
    sortBox_->addItem(QStringLiteral("Por prazo"), static_cast<int>(TaskController::ByDeadline));
    sortBox_->addItem(QStringLiteral("Por nome"), static_cast<int>(TaskController::ByName));
    sortBox_->addItem(QStringLiteral("Ordem de execução"), static_cast<int>(TaskController::ByExecution));
    connect(sortBox_, &QComboBox::currentIndexChanged, this, &TaskPage::refresh);

    dueBox_ = new QComboBox;
    dueBox_->addItem(QStringLiteral("Qualquer prazo"), static_cast<int>(TaskController::AnyDeadline));
    dueBox_->addItem(QStringLiteral("Vence hoje"), static_cast<int>(TaskController::DueToday));
    dueBox_->addItem(QStringLiteral("Próximos 7 dias"), static_cast<int>(TaskController::DueThisWeek));
    connect(dueBox_, &QComboBox::currentIndexChanged, this, &TaskPage::refresh);

    auto *newTask = new QPushButton(QStringLiteral("+  Nova tarefa"));
    newTask->setObjectName("primaryButton");
    newTask->setCursor(Qt::PointingHandCursor);
    connect(newTask, &QPushButton::clicked, this, &TaskPage::createTask);

    auto *topRow = new QHBoxLayout;
    topRow->setSpacing(10);
    topRow->addWidget(searchEdit_, 1);
    topRow->addWidget(sortBox_);
    topRow->addWidget(dueBox_);
    topRow->addWidget(newTask);
    layout->addLayout(topRow);

    // ------------------------------- Filtros ------------------------------
    auto *filterRow = new QHBoxLayout;
    filterRow->setSpacing(8);

    statusGroup_ = new QButtonGroup(this);
    statusGroup_->setExclusive(true);
    for (int i = 0; i < kStatusFilters; ++i) {
        auto *chip = new QPushButton(statusFilterText(i));
        chip->setObjectName("chip");
        chip->setCheckable(true);
        chip->setCursor(Qt::PointingHandCursor);
        chip->setProperty("alert", i == 4);
        statusButtons_[i] = chip;
        statusGroup_->addButton(chip, i);
        filterRow->addWidget(chip);
    }
    statusButtons_[0]->setChecked(true);
    connect(statusGroup_, &QButtonGroup::idClicked, this, [this](int id) {
        statusFilter_ = id;
        refresh();
    });

    filterRow->addStretch();

    // Prioridades: cada cor é um filtro; clicar de novo remove o filtro.
    priorityGroup_ = new QButtonGroup(this);
    priorityGroup_->setExclusive(false);
    for (task::Priority priority : {task::Priority::Low, task::Priority::Medium,
                                    task::Priority::High, task::Priority::Critical}) {
        const int value = static_cast<int>(priority);
        auto *chip = new QPushButton(task_format::priorityText(priority));
        chip->setObjectName("prioChip");
        chip->setProperty("prio", QString::number(value));
        chip->setCheckable(true);
        chip->setCursor(Qt::PointingHandCursor);
        priorityGroup_->addButton(chip, value);
        filterRow->addWidget(chip);
    }
    connect(priorityGroup_, &QButtonGroup::idClicked, this, [this](int id) {
        for (QAbstractButton *button : priorityGroup_->buttons()) {
            if (priorityGroup_->id(button) != id)
                button->setChecked(false);
        }
        QAbstractButton *clicked = priorityGroup_->button(id);
        priorityFilter_ = (clicked && clicked->isChecked()) ? id : -1;
        refresh();
    });
    layout->addLayout(filterRow);

    // -------------------------------- Lista -------------------------------
    auto *scroll = new QScrollArea;
    scroll->setObjectName("listScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *host = new QWidget;
    host->setObjectName("listHost");
    listLayout_ = new QVBoxLayout(host);
    listLayout_->setContentsMargins(0, 0, 6, 0);
    listLayout_->setSpacing(8);
    scroll->setWidget(host);

    layout->addWidget(scroll, 1);
}

QFrame *TaskPage::makeCard(const task::Task &task, bool isNext)
{
    const QString id = QString::fromStdString(task.id().value());
    const QString title = QString::fromStdString(task.title());
    const bool done = task.isCompleted();
    const QString prio = QString::number(static_cast<int>(task.priority()));
    const QString status = QString::number(static_cast<int>(task.status()));
    const QStringList waiting = controller_->blockers(id);
    const bool blocked = !waiting.isEmpty();

    auto *card = new QFrame;
    card->setObjectName("taskCard");
    card->setProperty("done", done);

    auto *outer = new QHBoxLayout(card);
    outer->setContentsMargins(12, 12, 14, 12);
    outer->setSpacing(12);

    // Faixa colorida da prioridade.
    auto *stripe = new QFrame;
    stripe->setObjectName("stripe");
    stripe->setProperty("prio", prio);
    stripe->setFixedWidth(6);
    outer->addWidget(stripe);

    // Botão redondo: concluir com um clique.
    auto *check = new QPushButton(done ? QStringLiteral("✓") : QString());
    check->setObjectName("checkButton");
    check->setProperty("done", done);
    check->setProperty("status", status);
    check->setProperty("blocked", blocked);
    if (!done) {
        check->setCursor(Qt::PointingHandCursor);
        check->setToolTip(blocked ? QStringLiteral("Aguardando outra tarefa")
                                  : QStringLiteral("Marcar como concluída"));
        connect(check, &QPushButton::clicked, this, [this, id]() { controller_->completeTask(id); });
    }
    outer->addWidget(check, 0, Qt::AlignVCenter);

    // Título, descrição e informações.
    auto *center = new QVBoxLayout;
    center->setSpacing(4);

    auto *titleLabel = new QLabel;
    titleLabel->setObjectName("cardTitle");
    titleLabel->setProperty("done", done);
    titleLabel->setTextFormat(Qt::RichText);
    titleLabel->setText(done ? QStringLiteral("<s>%1</s>").arg(title.toHtmlEscaped())
                             : title.toHtmlEscaped());
    titleLabel->setWordWrap(true);
    center->addWidget(titleLabel);

    QString description = QString::fromStdString(task.description()).simplified();
    if (!description.isEmpty()) {
        const QString full = description;
        if (description.size() > kDescriptionPreview)
            description = description.left(kDescriptionPreview) + QStringLiteral("…");
        auto *descriptionLabel = new QLabel(description);
        descriptionLabel->setObjectName("muted");
        descriptionLabel->setToolTip(full);
        descriptionLabel->setWordWrap(true);
        center->addWidget(descriptionLabel);
    }

    auto *meta = new QHBoxLayout;
    meta->setSpacing(10);

    if (isNext) {
        auto *nextBadge = new QLabel(QStringLiteral("Próxima"));
        nextBadge->setObjectName("nextBadge");
        meta->addWidget(nextBadge);
    }

    auto *priorityBadge = new QLabel(task_format::priorityText(task.priority()));
    priorityBadge->setObjectName("badge");
    priorityBadge->setProperty("prio", prio);
    meta->addWidget(priorityBadge);

    if (task.status() != task::Status::Pending) {
        auto *statusBadge = new QLabel(task_format::statusText(task.status()));
        statusBadge->setObjectName("statusBadge");
        statusBadge->setProperty("status", status);
        meta->addWidget(statusBadge);
    }

    auto *deadline = new QLabel(task_format::deadlineText(task));
    deadline->setObjectName("deadline");
    deadline->setProperty("state", task_format::deadlineState(task));
    meta->addWidget(deadline);
    meta->addStretch();
    center->addLayout(meta);

    if (blocked) {
        auto *waitingLabel = new QLabel(
            QStringLiteral("Aguardando: %1").arg(waiting.join(QStringLiteral(", "))));
        waitingLabel->setObjectName("blockedNote");
        waitingLabel->setWordWrap(true);
        center->addWidget(waitingLabel);
    }

    outer->addLayout(center, 1);

    // Ações: dependem do estado (regras do núcleo).
    auto *actions = new QHBoxLayout;
    actions->setSpacing(2);
    if (task.status() == task::Status::Pending) {
        auto *start = rowButton(QStringLiteral("Iniciar"), false, true);
        connect(start, &QPushButton::clicked, this, [this, id]() { controller_->startTask(id); });
        actions->addWidget(start);
    }
    if (!done) {
        auto *edit = rowButton(QStringLiteral("Editar"));
        connect(edit, &QPushButton::clicked, this, [this, id]() { editTask(id); });
        actions->addWidget(edit);
    }
    auto *remove = rowButton(QStringLiteral("Excluir"), true);
    connect(remove, &QPushButton::clicked, this, [this, id, title]() { deleteTask(id, title); });
    actions->addWidget(remove);
    outer->addLayout(actions);

    return card;
}

void TaskPage::refresh()
{
    // Contadores dos filtros de situação (sobre todas as tarefas).
    const std::vector<task::Task> all = controller_->allTasks();
    int counts[kStatusFilters] = {static_cast<int>(all.size()), 0, 0, 0, 0};
    for (const task::Task &task : all) {
        switch (task.status()) {
        case task::Status::Pending:    ++counts[1]; break;
        case task::Status::InProgress: ++counts[2]; break;
        case task::Status::Completed:  ++counts[3]; break;
        }
        if (task.isOverdue())
            ++counts[4];
    }
    for (int i = 0; i < kStatusFilters; ++i) {
        statusButtons_[i]->setText(
            QStringLiteral("%1  %2").arg(statusFilterText(i)).arg(counts[i]));
    }

    // Busca, faixa de prazo e ordenação vêm prontas do controller.
    const QString query = searchEdit_->text().trimmed();
    const std::vector<task::Task> found = controller_->list(
        query,
        static_cast<TaskController::SortMode>(sortBox_->currentData().toInt()),
        static_cast<TaskController::DueFilter>(dueBox_->currentData().toInt()));

    std::vector<const task::Task *> shown;
    for (const task::Task &task : found) {
        if (priorityFilter_ >= 0 && static_cast<int>(task.priority()) != priorityFilter_)
            continue;
        switch (statusFilter_) {
        case 1: if (task.status() != task::Status::Pending) continue; break;
        case 2: if (task.status() != task::Status::InProgress) continue; break;
        case 3: if (!task.isCompleted()) continue; break;
        case 4: if (!task.isOverdue()) continue; break;
        default: break;
        }
        shown.push_back(&task);
    }

    nextId_ = controller_->nextTaskId();

    clearLayout(listLayout_);

    if (shown.empty()) {
        auto *empty = new QLabel(all.empty()
            ? QStringLiteral("Nenhuma tarefa por aqui.\nClique em “Nova tarefa” para começar.")
            : QStringLiteral("Nenhuma tarefa encontrada."));
        empty->setObjectName("emptyState");
        empty->setAlignment(Qt::AlignCenter);
        listLayout_->addWidget(empty);

        // "Você quis dizer": palavra parecida (Levenshtein) com a que foi digitada.
        const QString guess = query.isEmpty() ? QString() : controller_->didYouMean(query);
        if (!guess.isEmpty()) {
            auto *suggestion = new QPushButton(
                QStringLiteral("Você quis dizer “%1”?").arg(guess));
            suggestion->setObjectName("linkButton");
            suggestion->setCursor(Qt::PointingHandCursor);
            connect(suggestion, &QPushButton::clicked, this, [this, guess]() {
                const QString text = searchEdit_->text();
                const int space = text.lastIndexOf(QLatin1Char(' '));
                searchEdit_->setText(text.left(space + 1) + guess);
            });
            listLayout_->addWidget(suggestion, 0, Qt::AlignHCenter);
        }
    } else {
        for (const task::Task *task : shown) {
            const bool isNext = !nextId_.isEmpty()
                && QString::fromStdString(task->id().value()) == nextId_;
            listLayout_->addWidget(makeCard(*task, isNext));
        }
    }
    listLayout_->addStretch();
}

// Autocompletar: sugere palavras (Trie) que começam com a última palavra digitada.
void TaskPage::updateSuggestions(const QString &text)
{
    const int space = text.lastIndexOf(QLatin1Char(' '));
    const QString head = text.left(space + 1);
    const QString prefix = text.mid(space + 1);

    QStringList options;
    for (const QString &word : controller_->suggestWords(prefix))
        options << head + word;
    completerModel_->setStringList(options);
    if (!options.isEmpty())
        completer_->complete();
}

void TaskPage::createTask()
{
    TaskDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Nova tarefa"));

    // Carrega as cinco tarefas mais frequentes.
    dialog.setTitleSuggestions(
        controller_->frequentTaskTitles(5)
    );
    // Se o núcleo recusar (ex.: prazo no passado), o formulário reabre com os dados.
    dialog.setPrerequisiteChoices(controller_->availablePrerequisites(QString()), {});

    while (dialog.exec() == QDialog::Accepted) {
        if (!confirmSimilar(dialog.title(), QString()))
            continue;
        if (controller_->createTask(dialog.title(), dialog.description(), dialog.priority(),
                                    dialog.deadline(), dialog.prerequisites())) {
            break;
        }
    }
}

void TaskPage::editTask(const QString &id)
{
    const std::optional<task::Task> task = controller_->task(id);
    if (!task)
        return;

    TaskDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Editar tarefa"));
    dialog.setTask(*task);
    dialog.setPrerequisiteChoices(controller_->availablePrerequisites(id),
                                  controller_->prerequisiteIds(id));

    while (dialog.exec() == QDialog::Accepted) {
        if (dialog.title() != QString::fromStdString(task->title())
            && !confirmSimilar(dialog.title(), id)) {
            continue;
        }
        if (controller_->updateTask(*task, dialog.title(), dialog.description(),
                                    dialog.priority(), dialog.deadline(),
                                    dialog.prerequisites())) {
            break;
        }
    }
}

void TaskPage::deleteTask(const QString &id, const QString &title)
{
    const auto answer = QMessageBox::question(
        this, QStringLiteral("Excluir tarefa"),
        QStringLiteral("Excluir a tarefa “%1”?").arg(title),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);

    if (answer == QMessageBox::Yes)
        controller_->deleteTask(id);
}

// Avisa quando já existe uma tarefa aberta parecida (igual, contida ou com erro
// de digitação). Retorna false se a pessoa preferir voltar e mudar o título.
bool TaskPage::confirmSimilar(const QString &title, const QString &ignoreId)
{
    const QString similar = controller_->similarTitle(title, ignoreId);
    if (similar.isEmpty())
        return true;

    const auto answer = QMessageBox::question(
        this, QStringLiteral("Tarefa parecida"),
        QStringLiteral("Já existe a tarefa “%1”. Salvar mesmo assim?").arg(similar),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    return answer == QMessageBox::Yes;
}
