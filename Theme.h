#pragma once

// 深色科技风主题（QSS + Fusion + 调色板）
// 抽成独立头文件，main.cpp 和离屏预览程序共用同一套样式

#include <QApplication>
#include <QStyleFactory>
#include <QFont>
#include <QPalette>

inline void applyDarkTheme(QApplication& app)
{
    // ---- Fusion style as base ----
    app.setStyle(QStyleFactory::create("Fusion"));
    app.setFont(QFont("Microsoft YaHei UI", 10));

    // ---- Dark palette base (covers anything the stylesheet misses) ----
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(0x14, 0x18, 0x1F));
    pal.setColor(QPalette::WindowText, QColor(0xE6, 0xEB, 0xF2));
    pal.setColor(QPalette::Base, QColor(0x17, 0x1C, 0x25));
    pal.setColor(QPalette::Text, QColor(0xE6, 0xEB, 0xF2));
    pal.setColor(QPalette::Button, QColor(0x23, 0x2B, 0x38));
    pal.setColor(QPalette::ButtonText, QColor(0xC7, 0xD0, 0xDC));
    pal.setColor(QPalette::Highlight, QColor(0x00, 0xC8, 0xD7));
    pal.setColor(QPalette::HighlightedText, QColor(0x06, 0x20, 0x26));
    app.setPalette(pal);

    // ---- Global dark tech stylesheet ----
    app.setStyleSheet(R"(
        /* ================= 基础 ================= */
        QWidget { color: #E6EBF2; font-size: 10pt; }
        QMainWindow, QDialog { background-color: #14181F; }
        QStackedWidget { background: transparent; }
        QLabel { color: #C7D0DC; background: transparent; }

        /* ================= 侧边栏 ================= */
        #sidebar {
            background-color: #191E28;
            border-right: 1px solid #242C39;
        }
        #logoTitle { color: #FFFFFF; font-size: 15pt; font-weight: bold; }
        #logoSub   { color: #6B7687; font-size: 9pt; }
        #versionLabel { color: #556073; font-size: 8pt; }

        QListWidget#navList {
            background: transparent;
            border: none;
            outline: none;
            font-size: 11pt;
            color: #9AA5B5;
        }
        QListWidget#navList::item {
            padding: 12px 14px;
            margin: 3px 2px;
            border-radius: 8px;
            color: #9AA5B5;
        }
        QListWidget#navList::item:hover {
            background: #232B38;
            color: #D7DEE8;
        }
        QListWidget#navList::item:selected {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                        stop:0 #0E4550, stop:1 #1B2733);
            color: #4DD8E8;
            font-weight: bold;
        }

        /* ================= 页面标题 ================= */
        #pageTitle    { color: #FFFFFF; font-size: 17pt; font-weight: bold; }
        #pageSubtitle { color: #8A94A6; font-size: 10pt; }

        /* ================= 主按钮（开始计算） ================= */
        QPushButton#primaryBtn {
            border: none;
            border-radius: 10px;
            padding: 12px 24px;
            min-height: 28px;
            font-size: 14pt;
            font-weight: bold;
            color: #062026;
            background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                          stop:0 #00D4E8, stop:1 #00A8C8);
        }
        QPushButton#primaryBtn:hover {
            background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                          stop:0 #2FE0F0, stop:1 #00B6D6);
        }
        QPushButton#primaryBtn:pressed  { background-color: #0095B0; }
        QPushButton#primaryBtn:disabled { background-color: #2A3240; color: #6B7687; }

        /* ================= 参数页切换按钮 ================= */
        QPushButton#tabBtn {
            background-color: #1F2632;
            border: 1px solid #2E3949;
            border-radius: 8px;
            padding: 8px 18px;
            color: #9AA5B5;
            font-size: 11pt;
        }
        QPushButton#tabBtn:hover {
            border-color: #3D4A5C;
            color: #D7DEE8;
        }
        QPushButton#tabBtn:checked {
            background-color: #0E4550;
            border-color: #00C8D7;
            color: #4DD8E8;
            font-weight: bold;
        }

        /* ================= 输入框 ================= */
        QLineEdit {
            background-color: #171C25;
            border: 1px solid #2E3949;
            border-radius: 6px;
            padding: 7px 12px;
            color: #E6EBF2;
            font-size: 11pt;
            placeholder-text-color: #556073;
            selection-background-color: #00A8C8;
        }
        QLineEdit:focus { border-color: #00C8D7; }

        /* ================= 下拉选择框 ================= */
        QComboBox {
            background-color: #171C25;
            border: 1px solid #2E3949;
            border-radius: 6px;
            padding: 6px 12px;
            color: #E6EBF2;
            font-size: 11pt;
        }
        QComboBox:hover { border-color: #3D4A5C; }
        QComboBox:focus { border-color: #00C8D7; }
        QComboBox::drop-down {
            border: none;
            width: 26px;
            subcontrol-origin: padding;
            subcontrol-position: center right;
        }
        QComboBox::down-arrow {
            image: url(:/guagua/resources/arrow_down.svg);
            width: 12px;
            height: 12px;
        }
        QComboBox QAbstractItemView {
            background-color: #1F2632;
            border: 1px solid #2E3949;
            border-radius: 6px;
            color: #E6EBF2;
            selection-background-color: #0E4550;
            selection-color: #4DD8E8;
            outline: none;
            padding: 4px;
        }

        /* ================= 分组框（卡片） ================= */
        QGroupBox {
            background-color: #1F2632;
            border: 1px solid #2A3342;
            border-radius: 10px;
            margin-top: 16px;
            padding: 14px 12px 10px 12px;
            font-size: 13pt;
            font-weight: bold;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 14px;
            padding: 0 6px;
            color: #4DD8E8;
        }

        #progressLabel { color: #C7D0DC; font-size: 11pt; }

        /* ================= 参数行 ================= */
        #paramName  { color: #9AA5B5; font-size: 11pt; }
        #paramValue { color: #FFFFFF; font-size: 14pt; font-weight: bold; }
        #paramUnit  { color: #6B7687; font-size: 9pt; }
        #fieldLabel { color: #9AA5B5; font-size: 10pt; }

        /* ================= 菜单栏 ================= */
        QMenuBar {
            background-color: #191E28;
            border-bottom: 1px solid #242C39;
            color: #C7D0DC;
            font-size: 10pt;
        }
        QMenuBar::item { padding: 5px 12px; border-radius: 4px; }
        QMenuBar::item:selected { background: #232B38; color: #4DD8E8; }

        QMenu {
            background-color: #1F2632;
            border: 1px solid #2E3949;
            padding: 6px 2px;
            color: #C7D0DC;
        }
        QMenu::item {
            padding: 7px 30px 7px 18px;
            border-radius: 4px;
            margin: 1px 6px;
        }
        QMenu::item:selected { background: #0E4550; color: #4DD8E8; }
        QMenu::separator { height: 1px; background: #2E3949; margin: 4px 10px; }

        /* ================= 状态栏 / 工具栏 ================= */
        QStatusBar {
            background-color: #191E28;
            border-top: 1px solid #242C39;
            color: #8A94A6;
            font-size: 9pt;
        }
        QStatusBar QLabel { color: #8A94A6; }
        QToolBar {
            background-color: #191E28;
            border-bottom: 1px solid #242C39;
            spacing: 8px;
        }

        /* ================= 滚动条 ================= */
        QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
        QScrollBar::handle:vertical { background: #2E3949; border-radius: 5px; min-height: 30px; }
        QScrollBar::handle:vertical:hover { background: #3D4A5C; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
        QScrollBar::handle:horizontal { background: #2E3949; border-radius: 5px; min-width: 30px; }
        QScrollBar::handle:horizontal:hover { background: #3D4A5C; }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }

        /* ================= 历史记录（结果库） ================= */
        QPushButton#ghostBtn {
            background-color: #1F2632;
            border: 1px solid #2E3949;
            border-radius: 8px;
            padding: 7px 16px;
            color: #9AA5B5;
            font-size: 10pt;
        }
        QPushButton#ghostBtn:hover { border-color: #3D4A5C; color: #D7DEE8; }
        QPushButton#ghostBtn:pressed { background-color: #232B38; }

        /* ================= 跳变设置（方案列表） ================= */
        QScrollArea#schemeScroll { background: transparent; border: none; }
        QScrollArea#schemeScroll > QWidget > QWidget { background: transparent; }
        QFrame#schemeRow {
            background-color: #171C25;
            border: 1px solid #2A3342;
            border-radius: 8px;
        }
        QPushButton#delBtn {
            background-color: #1F2632;
            border: 1px solid #2E3949;
            border-radius: 6px;
            padding: 6px 14px;
            color: #9AA5B5;
            font-size: 10pt;
        }
        QPushButton#delBtn:hover { border-color: #8C4A4A; color: #F28B8B; }
        QPushButton#delBtn:pressed { background-color: #232B38; }

        #statLabel { color: #8A94A6; font-size: 10pt; }
        #emptyHint { color: #556073; font-size: 11pt; }

        QTableWidget#historyTable {
            background-color: #171C25;
            alternate-background-color: #1B2129;
            border: 1px solid #2A3342;
            border-radius: 10px;
            color: #C7D0DC;
            font-size: 10pt;
            outline: none;
        }
        QTableWidget#historyTable::item { padding: 3px 6px; }
        QTableWidget#historyTable::item:selected { background-color: #0E4550; color: #4DD8E8; }
        QTableWidget#historyTable::item:hover { background-color: #1F2836; }

        QHeaderView::section {
            background-color: #1B222C;
            color: #8A94A6;
            border: none;
            border-bottom: 1px solid #2A3342;
            padding: 8px 6px;
            font-size: 9pt;
            font-weight: bold;
        }
        QTableCornerButton::section { background-color: #1B222C; border: none; }

        /* ================= 消息框 ================= */
        QMessageBox { background-color: #1F2632; }
        QMessageBox QLabel { color: #E6EBF2; font-size: 11pt; }
    )");
}
