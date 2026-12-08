#pragma once

// 「历史记录」页：只读列表，展示库里已有的每次交付
// 一期不做详情曲线与对比，双击某行打开原始快照文件。

#include <QString>
#include <QVector>
#include <QWidget>

class QLabel;
class QTableWidget;
class SimDatabase;

class HistoryPage : public QWidget
{
public:
    explicit HistoryPage(SimDatabase* db, QWidget* parent = nullptr);

    void refresh();

private:
    SimDatabase*   m_db = nullptr;
    QTableWidget*  m_table = nullptr;
    QLabel*        m_empty = nullptr;
    QLabel*        m_stat = nullptr;
    QVector<QString> m_snapshotPaths;   // 与表格行一一对应，双击时用来打开快照
};
