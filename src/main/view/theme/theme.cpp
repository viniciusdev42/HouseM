#include "theme.hpp"

namespace theme {

namespace {

// Cores por prioridade: 0 Baixa, 1 Média, 2 Alta, 3 Urgente.
struct PriorityColors {
    const char *accent;      // faixa lateral e contorno
    const char *text;        // texto sobre fundo claro
    const char *tint;        // fundo suave da etiqueta
    const char *checkedText; // texto do botão de filtro marcado
};

constexpr PriorityColors kPriority[4] = {
    {"#3B82C4", "#256AA8", "#E2EEF9", "#FFFFFF"}, // Baixa    - azul
    {"#E5A800", "#8A6200", "#FFF1C2", "#3A2A00"}, // Média    - amarelo
    {"#EE7424", "#B8500F", "#FDE6D6", "#FFFFFF"}, // Alta     - laranja
    {"#D32F2F", "#B42323", "#FBDADA", "#FFFFFF"}, // Urgente  - vermelho
};

QString priorityRules()
{
    QString rules;
    for (int i = 0; i < 4; ++i) {
        const PriorityColors &c = kPriority[i];
        rules += QStringLiteral(R"(
        QFrame#stripe[prio="%1"] { background:%2; border-radius:3px; }
        QLabel#badge[prio="%1"] {
            color:%3; background:%4; border-radius:9px;
            padding:3px 10px; font-size:12px; font-weight:600;
        }
        QPushButton#prioChip[prio="%1"] { color:%3; border:1px solid %2; }
        QPushButton#prioChip[prio="%1"]:hover { background:%4; }
        QPushButton#prioChip[prio="%1"]:checked { background:%2; color:%5; border-color:%2; }
        )")
                     .arg(i)
                     .arg(QLatin1String(c.accent), QLatin1String(c.text),
                          QLatin1String(c.tint), QLatin1String(c.checkedText));
    }
    return rules;
}

} // namespace

const QString &styleSheet()
{
    static const QString sheet = QStringLiteral(R"(
        QWidget { color:#26323A; font-size:14px; }
        QMainWindow, QDialog { background:#F5F2EC; }

        /* ---------- Lista ---------- */
        QScrollArea#listScroll { background:transparent; border:none; }
        QScrollArea#listScroll > QWidget { background:transparent; }
        QWidget#listHost { background:transparent; }
        QLabel#emptyState { color:#7A858C; font-size:15px; padding:60px 20px; }
        QLabel#muted { color:#6B7780; font-size:13px; }

        /* ---------- Cartão de tarefa ---------- */
        QFrame#taskCard { background:white; border:1px solid #E7E2D8; border-radius:10px; }
        QFrame#taskCard[done="true"] { background:#FAF8F4; }
        QLabel#cardTitle { font-size:15px; font-weight:600; }
        QLabel#cardTitle[done="true"] { color:#9AA3A9; }
        QLabel#statusBadge {
            border-radius:9px; padding:3px 10px; font-size:12px; font-weight:600;
        }
        QLabel#statusBadge[status="1"] { color:#1F5FA8; background:#E1ECF8; }
        QLabel#statusBadge[status="2"] { color:#1E7B55; background:#DDF3E8; }
        QLabel#deadline { color:#6B7780; font-size:13px; }
        QLabel#deadline[state="today"]   { color:#B26A00; font-weight:600; }
        QLabel#deadline[state="overdue"] { color:#C62828; font-weight:600; }

        QPushButton#checkButton {
            background:white; border:2px solid #C9C3B6; border-radius:15px;
            min-width:30px; max-width:30px; min-height:30px; max-height:30px;
            color:white; font-weight:700; padding:0;
        }
        QPushButton#checkButton:hover { border-color:#2A9D6F; background:#E6F5EE; }
        QPushButton#checkButton[status="1"] { border-color:#3B82C4; }
        QPushButton#checkButton[done="true"],
        QPushButton#checkButton[done="true"]:hover { background:#2A9D6F; border-color:#2A9D6F; }

        QPushButton#rowButton {
            background:transparent; border:none; border-radius:6px;
            color:#4A5861; padding:6px 10px; font-weight:600;
        }
        QPushButton#rowButton:hover { background:#F0ECE3; }
        QPushButton#rowButton[accent="true"] { color:#1F5FA8; }
        QPushButton#rowButton[accent="true"]:hover { background:#E1ECF8; }
        QPushButton#rowButton[danger="true"] { color:#C62828; }
        QPushButton#rowButton[danger="true"]:hover { background:#FBDADA; }

        /* ---------- Filtros ---------- */
        QPushButton#chip {
            background:transparent; border:1px solid #D9D3C7; border-radius:15px;
            padding:6px 13px; color:#4A5861;
        }
        QPushButton#chip:hover { background:#EAE5DA; }
        QPushButton#chip:checked { background:#2B3A42; color:white; border-color:#2B3A42; }
        QPushButton#chip[alert="true"]:!checked { color:#C62828; border-color:#EFB8B8; }
        QPushButton#prioChip {
            background:white; border-radius:15px; padding:6px 13px; font-weight:600;
        }
        QPushButton#suggestion {
            background:#EFEAE0; border:none; border-radius:12px;
            padding:5px 11px; font-size:12px; color:#4A5861;
        }
        QPushButton#suggestion:hover { background:#E4DED1; }

        QLabel#nextBadge {
            color:white; background:#2B3A42; border-radius:9px;
            padding:3px 10px; font-size:12px; font-weight:600;
        }
        QLabel#blockedNote { color:#8A6200; font-size:13px; }
        QPushButton#checkButton[blocked="true"] { border:2px dashed #C9C3B6; background:#F0ECE3; }
        QPushButton#linkButton {
            color:#1F5FA8; background:transparent; border:none; font-weight:600; padding:6px;
        }
        QPushButton#linkButton:hover { text-decoration:underline; }

        /* ---------- Campos ---------- */
        QLineEdit, QDateTimeEdit, QPlainTextEdit {
            background:white; border:1px solid #D9D3C7; border-radius:8px;
            padding:8px 10px; color:#26323A;
        }
        QComboBox {
            background:white; border:1px solid #D9D3C7; border-radius:8px;
            padding:8px 10px; color:#26323A; min-width:120px;
        }
        QComboBox:focus { border-color:#2B3A42; }
        QComboBox QAbstractItemView {
            background:white; selection-background-color:#EFEAE0; selection-color:#26323A;
        }
        QListWidget { background:white; border:1px solid #D9D3C7; border-radius:8px; padding:4px; }
        QLineEdit:focus, QDateTimeEdit:focus, QPlainTextEdit:focus { border-color:#2B3A42; }
        QDateTimeEdit:disabled { background:#EFEAE0; color:#9AA3A9; }
        QLabel#formError { color:#C62828; }

        /* ---------- Botões ---------- */
        QPushButton#primaryButton {
            color:white; background:#2B3A42; border:none; border-radius:8px;
            padding:10px 18px; font-weight:600;
        }
        QPushButton#primaryButton:hover { background:#1D292F; }
        QPushButton#secondaryButton {
            color:#26323A; background:white; border:1px solid #D9D3C7;
            border-radius:8px; padding:10px 18px;
        }
        QPushButton#secondaryButton:hover { background:#F0ECE3; }
    )") + priorityRules();
    return sheet;
}

} // namespace theme
