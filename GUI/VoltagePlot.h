#pragma once
#include <QWidget>
#include <QVector>

struct VoltagePoint {
    double timeSeconds;
    double ain0;
    double ain1;
};

class VoltagePlot : public QWidget {
public:
    explicit VoltagePlot(QWidget *parent = nullptr);
    void addPoint(double timeSeconds, double ain0, double ain1);
    void clearPlot();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<VoltagePoint> m_points;
    const double m_windowSeconds = 15.0;
};
