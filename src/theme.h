#pragma once

// Central look & feel: one application-wide stylesheet with a calm light and a dark theme.
// All colours live in tokens() - widgets never hard-code colours, they only set
// objectNames / dynamic properties (role, state, invalid) that the stylesheet styles.

#include <QApplication>
#include <QColor>
#include <QMap>
#include <QPalette>
#include <QSettings>
#include <QString>

namespace Theme {

inline bool &darkFlag()
{
    static bool dark = false;
    return dark;
}

inline bool isDark() { return darkFlag(); }

inline QMap<QString, QString> tokens(bool dark)
{
    if (dark) {
        return {
            {"bg", "#12161c"},          {"surface", "#1a2029"},     {"surfaceAlt", "#202833"},
            {"border", "#2c3543"},      {"borderStrong", "#3a4658"}, {"text", "#e3e7ee"},
            {"muted", "#97a1b0"},       {"accent", "#7d92ff"},      {"accentHover", "#97a8ff"},
            {"accentText", "#10131c"},  {"accentSoft", "#27305a"},  {"sidebar", "#161b23"},
            {"inputBg", "#151b23"},     {"danger", "#f28b82"},      {"dangerSoft", "#3b2227"},
            {"dangerSolid", "#c44a4a"}, {"dangerSolidHover", "#d85b5b"},
            {"success", "#6fd49a"},     {"successSoft", "#1c3427"}, {"warn", "#f0c36a"},
            {"warnSoft", "#3b3118"},    {"selection", "#2a3766"},   {"selectionText", "#eef1ff"},
            {"scroll", "#3a4658"},
        };
    }
    return {
        {"bg", "#f3f5f9"},          {"surface", "#ffffff"},     {"surfaceAlt", "#f7f9fc"},
        {"border", "#e1e6ee"},      {"borderStrong", "#c9d1de"}, {"text", "#1f2937"},
        {"muted", "#667085"},       {"accent", "#3d5bd9"},      {"accentHover", "#324ac0"},
        {"accentText", "#ffffff"},  {"accentSoft", "#e8ecfd"},  {"sidebar", "#ffffff"},
        {"inputBg", "#f9fafc"},     {"danger", "#b3342c"},      {"dangerSoft", "#fdecea"},
        {"dangerSolid", "#c0392b"}, {"dangerSolidHover", "#a93226"},
        {"success", "#1d7a4b"},     {"successSoft", "#e5f5ec"}, {"warn", "#8a5a00"},
        {"warnSoft", "#fff3d1"},    {"selection", "#dfe6ff"},   {"selectionText", "#1c2a6b"},
        {"scroll", "#c9d1de"},
    };
}

inline QColor lowStockBackground() { return isDark() ? QColor("#3b3118") : QColor("#fff3d1"); }
inline QColor lowStockForeground() { return isDark() ? QColor("#f0c36a") : QColor("#8a5a00"); }

// NOTE: the stylesheet is assembled from several raw string literals because MSVC
// limits a single string literal to ~16 KB.
inline QString buildStyleSheet(bool dark)
{
    QString q;

    // ---- base -----------------------------------------------------------------------
    q += R"(
QWidget {
    color: @text@;
    font-family: "Segoe UI Variable Text", "Segoe UI", "Noto Sans", "Helvetica Neue", Arial, sans-serif;
    font-size: 10pt;
    font-weight: 400;
}
QMainWindow, QDialog, QWidget#centralwidget { background-color: @bg@; }
QToolTip {
    background-color: @surface@; color: @text@;
    border: 1px solid @borderStrong@; padding: 5px 8px; border-radius: 6px;
}
QMenuBar { background-color: @surface@; border-bottom: 1px solid @border@; padding: 4px 8px; }
QStatusBar { background-color: @surface@; color: @muted@; border-top: 1px solid @border@; }
QStatusBar::item { border: none; }
QStatusBar QLabel { color: @muted@; }
QMessageBox { background-color: @surface@; }
QMessageBox QLabel { color: @text@; }

QLabel { background: transparent; }
QLabel#userLabel { font-weight: 600; padding-right: 8px; }
QLabel#brandTitle { font-size: 13pt; font-weight: 700; letter-spacing: 1px; padding: 2px 0; }
QLabel#brandSub { color: @muted@; font-size: 9pt; }
QLabel#sideSection { color: @muted@; font-size: 8pt; font-weight: 700; letter-spacing: 1px; padding-top: 12px; }
QLabel#sideHint { color: @muted@; font-size: 8.5pt; }
QLabel#cardTitle { font-size: 15pt; font-weight: 600; }
QLabel#cardSubtitle { color: @muted@; font-size: 9.5pt; padding-bottom: 6px; }
QLabel[role="fieldLabel"] { color: @muted@; font-size: 9.5pt; font-weight: 600; padding-top: 6px; }

QLabel[role="chip"] {
    background-color: @accentSoft@; color: @accent@;
    border-radius: 12px; padding: 4px 12px; font-weight: 600;
}
QLabel[role="chip"][state="warn"] { background-color: @warnSoft@; color: @warn@; }
QLabel[role="chip"][state="ok"] { background-color: @successSoft@; color: @success@; }

QLabel[role="status"] { border-radius: 8px; padding: 9px 12px; background-color: transparent; }
QLabel[role="status"][state="ok"] { background-color: @successSoft@; color: @success@; }
QLabel[role="status"][state="error"] { background-color: @dangerSoft@; color: @danger@; }
QLabel[role="status"][state="info"] { background-color: @accentSoft@; color: @accent@; }
)";

    // ---- containers -----------------------------------------------------------------
    q += R"(
QFrame#sidebar { background-color: @sidebar@; border-right: 1px solid @border@; }
QFrame#formCard, QFrame#kpiCard {
    background-color: @surface@; border: 1px solid @border@; border-radius: 14px;
}
QFrame#formCard QLabel, QFrame#kpiCard QLabel { background: transparent; }
QFrame#loginCard {
    background-color: @surface@; border: 1px solid @border@; border-radius: 16px;
}

QGroupBox { background: transparent; border: none; margin: 0; padding: 0; }
QGroupBox::title { subcontrol-origin: margin; padding: 0; }
QGroupBox[role="field"] { margin-top: 22px; }
QGroupBox[role="field"]::title {
    subcontrol-origin: margin; subcontrol-position: top left;
    color: @muted@; font-size: 9.5pt; font-weight: 600; padding: 0;
}

QTabWidget::pane {
    border: 1px solid @border@; border-radius: 12px; background-color: @surface@; top: -1px;
}
QTabBar { background: transparent; }
QTabBar::tab {
    background: transparent; color: @muted@; padding: 9px 18px; margin-right: 2px;
    border: none; border-bottom: 2px solid transparent; font-weight: 600;
}
QTabBar::tab:hover { color: @text@; }
QTabBar::tab:selected { color: @accent@; border-bottom: 2px solid @accent@; }
QTabWidget#tabWidget QTabBar::tab { min-width: 150px; max-width: 400px; }

QToolBox::tab {
    background-color: @surfaceAlt@; color: @text@; border: 1px solid @border@;
    border-radius: 8px; padding: 7px 10px; font-weight: 600;
}
QToolBox::tab:selected { background-color: @accentSoft@; color: @accent@; border-color: @accentSoft@; }
QToolBox { background: transparent; }

QScrollArea { background: transparent; border: none; }
QScrollBar:vertical { background: transparent; width: 12px; margin: 2px; }
QScrollBar::handle:vertical { background: @scroll@; border-radius: 4px; min-height: 28px; }
QScrollBar::handle:vertical:hover { background: @muted@; }
QScrollBar:horizontal { background: transparent; height: 12px; margin: 2px; }
QScrollBar::handle:horizontal { background: @scroll@; border-radius: 4px; min-width: 28px; }
QScrollBar::handle:horizontal:hover { background: @muted@; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
)";

    // ---- inputs & buttons -----------------------------------------------------------
    q += R"(
QLineEdit, QComboBox, QSpinBox, QDateEdit {
    background-color: @inputBg@; color: @text@;
    border: 1px solid @border@; border-radius: 8px; padding: 7px 11px; min-height: 22px;
    selection-background-color: @accent@; selection-color: @accentText@;
}
QLineEdit:hover, QComboBox:hover { border-color: @borderStrong@; }
QLineEdit:focus, QComboBox:focus { background-color: @surface@; border: 2px solid @accent@; padding: 6px 10px; }
QLineEdit:read-only { background-color: @surfaceAlt@; color: @muted@; }
QLineEdit:disabled, QComboBox:disabled { color: @muted@; background-color: @surfaceAlt@; }
QLineEdit[invalid="true"] { border: 2px solid @danger@; background-color: @dangerSoft@; padding: 6px 10px; }
QComboBox::drop-down { border: none; width: 26px; }
QComboBox QAbstractItemView, QListView {
    background-color: @surface@; color: @text@; border: 1px solid @borderStrong@;
    selection-background-color: @selection@; selection-color: @selectionText@; outline: 0;
}

QCheckBox { spacing: 8px; background: transparent; }

QPushButton {
    background-color: @surface@; color: @text@;
    border: 1px solid @borderStrong@; border-radius: 8px; padding: 7px 16px; font-weight: 600;
}
QPushButton:hover { background-color: @surfaceAlt@; border-color: @muted@; }
QPushButton:pressed { background-color: @accentSoft@; }
QPushButton:disabled { color: @muted@; background-color: @surfaceAlt@; border-color: @border@; }
QPushButton:focus { border: 1px solid @accent@; }

QPushButton#primaryAction, QPushButton#anmelden {
    background-color: @accent@; color: @accentText@; border: none;
    padding: 10px 20px; font-weight: 700; min-height: 22px;
}
QPushButton#primaryAction:hover, QPushButton#anmelden:hover { background-color: @accentHover@; }
QPushButton#primaryAction:disabled { background-color: @borderStrong@; color: @surface@; }

QPushButton#dangerBtn { background-color: transparent; color: @danger@; border: 1px solid @danger@; }
QPushButton#dangerBtn:hover { background-color: @dangerSoft@; }

QPushButton#navBtn {
    background-color: transparent; color: @text@; border: none; border-radius: 8px;
    padding: 10px 14px; text-align: left; font-weight: 500;
}
QPushButton#navBtn:hover { background-color: @surfaceAlt@; }
QPushButton#navBtn:checked { background-color: @accentSoft@; color: @accent@; font-weight: 700; }
)";

    // ---- tables, trees, login --------------------------------------------------------
    q += R"(
QTableView {
    background-color: @surface@; alternate-background-color: @surfaceAlt@; color: @text@;
    gridline-color: transparent; border: 1px solid @border@; border-radius: 10px;
    selection-background-color: @selection@; selection-color: @selectionText@; outline: 0;
}
QTableView::item { padding: 4px 10px; border: none; }
QTableCornerButton::section { background-color: @surfaceAlt@; border: none; }
QHeaderView { background: transparent; }
QHeaderView::section {
    background-color: @surfaceAlt@; color: @muted@; font-weight: 600;
    padding: 9px 12px; border: none; border-bottom: 1px solid @border@;
}

QTreeWidget#treeWidget {
    background-color: @surfaceAlt@; color: @text@; border: 1px solid @border@;
    border-radius: 10px; padding: 6px; outline: 0;
}
QTreeWidget#treeWidget::item { padding: 7px 8px; border-radius: 6px; }
QTreeWidget#treeWidget::item:hover { background-color: @border@; }
QTreeWidget#treeWidget::item:selected { background-color: @accentSoft@; color: @accent@; }

QLabel#brandLbl { font-size: 17pt; font-weight: 700; letter-spacing: 2px; }
QLabel#subLbl { color: @muted@; font-size: 9pt; }
QLabel#errorLbl { color: @danger@; background-color: @dangerSoft@; border-radius: 8px; padding: 8px 12px; }
QLabel#capsLbl { color: @warn@; font-size: 9pt; }
)";

    const QMap<QString, QString> t = tokens(dark);
    for (auto it = t.cbegin(); it != t.cend(); ++it)
        q.replace("@" + it.key() + "@", it.value());
    return q;
}

inline QPalette buildPalette(bool dark)
{
    const QMap<QString, QString> t = tokens(dark);
    QPalette p;
    p.setColor(QPalette::Window, QColor(t["bg"]));
    p.setColor(QPalette::WindowText, QColor(t["text"]));
    p.setColor(QPalette::Base, QColor(t["inputBg"]));
    p.setColor(QPalette::AlternateBase, QColor(t["surfaceAlt"]));
    p.setColor(QPalette::Text, QColor(t["text"]));
    p.setColor(QPalette::Button, QColor(t["surface"]));
    p.setColor(QPalette::ButtonText, QColor(t["text"]));
    p.setColor(QPalette::ToolTipBase, QColor(t["surface"]));
    p.setColor(QPalette::ToolTipText, QColor(t["text"]));
    p.setColor(QPalette::Highlight, QColor(t["accent"]));
    p.setColor(QPalette::HighlightedText, QColor(t["accentText"]));
    p.setColor(QPalette::PlaceholderText, QColor(t["muted"]));
    p.setColor(QPalette::Link, QColor(t["accent"]));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(t["muted"]));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(t["muted"]));
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(t["muted"]));
    return p;
}

inline void apply(bool dark)
{
    darkFlag() = dark;
    qApp->setPalette(buildPalette(dark));
    qApp->setStyleSheet(buildStyleSheet(dark));
}

inline void loadAndApply()
{
    QSettings s;
    apply(s.value("ui/darkMode", false).toBool());
}

inline void saveMode(bool dark)
{
    QSettings s;
    s.setValue("ui/darkMode", dark);
}

} // namespace Theme
