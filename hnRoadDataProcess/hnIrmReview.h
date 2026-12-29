#pragma once
#include <QtWidgets>
#include <functional>

// 以毫米为键，缺测点不移动后续记录，点测和区间结果分开定位。
struct hnIrmSeries
{
    QString name;
    QString unit;
    int step;
    double threshold;
    bool lower;
    QMap<int, QVector<double>> records;
    int key(double dmi) const;
    int extreme(int begin, int end) const;
    double score(int index) const;
};

class hnIrmReview : public QWidget
{
public:
    explicit hnIrmReview(QWidget* parent);
    void load(const QString& root, const QString& iri, double diff);
    void track(double dmi, double start, double length);
    QString summary(double dmi) const;
    std::function<void(double, int, int)> jump;
    std::function<void()> calculate;
    std::function<void(int)> changed;
    std::function<void()> mark;
    void selectSpan(int meters);

private:
    void rebuild();
    void navigate(int delta);
    void seek(int key);
    void refresh();
    void paintChart(QPainter& painter);
    void exportRows();
    bool eventFilter(QObject* watched, QEvent* event) override;
    QRect plot() const;
    int left() const;
    int span() const;
    QVector<hnIrmSeries> m_data;
    QTabBar* m_tabs;
    QTabBar* m_spans;
    QLabel* m_value;
    QLabel* m_count;
    QDoubleSpinBox* m_limit;
    QWidget* m_chart;
    QToolButton* m_prev;
    QToolButton* m_next;
    QToolButton* m_peak;
    QVector<QPair<int,int>> m_ranges;
    double m_dmi;
    double m_start;
    double m_length;
    double m_diff;
};
