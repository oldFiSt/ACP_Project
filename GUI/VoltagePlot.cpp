#include "VoltagePlot.h"
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QFont>
#include <algorithm>
#include <cmath>

VoltagePlot::VoltagePlot(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(330);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void VoltagePlot::addPoint(double timeSeconds, double ain0, double ain1)
{
    if (!std::isfinite(timeSeconds) || !std::isfinite(ain0) || !std::isfinite(ain1)) return;
    m_points.append({timeSeconds, ain0, ain1});
    while (!m_points.isEmpty() && m_points.front().timeSeconds < timeSeconds - 60.0)
        m_points.removeFirst();
    update();
}

void VoltagePlot::clearPlot()
{
    m_points.clear();
    update();
}

void VoltagePlot::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor("#121b2b"));

    const QRectF graph = QRectF(rect()).adjusted(76, 25, -25, -53);
    if (graph.width() < 50 || graph.height() < 60) return;

    double endTime = m_points.isEmpty() ? m_windowSeconds :
                     std::max(m_windowSeconds, m_points.back().timeSeconds);
    double startTime = endTime - m_windowSeconds;

    double minV = 0.0, maxV = 1.0;
    bool found = false;
    for (const auto &p : m_points) {
        if (p.timeSeconds < startTime) continue;
        if (!found) {
            minV = std::min(p.ain0, p.ain1);
            maxV = std::max(p.ain0, p.ain1);
            found = true;
        } else {
            minV = std::min(minV, std::min(p.ain0, p.ain1));
            maxV = std::max(maxV, std::max(p.ain0, p.ain1));
        }
    }
    // Include the reference line at 0 V, and avoid a cramped vertical scale.
    minV = std::min(minV, 0.0);
    maxV = std::max(maxV, 0.0);
    if (maxV - minV < 0.20) {
        double center = 0.5 * (maxV + minV);
        minV = center - 0.10;
        maxV = center + 0.10;
    } else {
        double padding = 0.12 * (maxV - minV);
        minV -= padding;
        maxV += padding;
    }

    auto toX = [&](double t) { return graph.left() + (t - startTime) / m_windowSeconds * graph.width(); };
    auto toY = [&](double v) { return graph.bottom() - (v - minV) / (maxV - minV) * graph.height(); };

    QFont labels = painter.font();
    labels.setPointSize(9);
    painter.setFont(labels);
    for (int i = 0; i <= 5; ++i) {
        const double y = graph.top() + i * graph.height() / 5.0;
        const double v = maxV - (maxV - minV) * i / 5.0;
        painter.setPen(QPen(QColor("#2c3b51"), 1));
        painter.drawLine(QPointF(graph.left(), y), QPointF(graph.right(), y));
        painter.setPen(QColor("#9eafc4"));
        painter.drawText(QRectF(5, y - 12, 64, 24), Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(v, 'f', 3));
    }
    for (int i = 0; i <= 5; ++i) {
        double t = startTime + i * m_windowSeconds / 5.0;
        double x = toX(t);
        painter.setPen(QPen(QColor("#26354b"), 1));
        painter.drawLine(QPointF(x, graph.top()), QPointF(x, graph.bottom()));
        painter.setPen(QColor("#9eafc4"));
        painter.drawText(QRectF(x - 28, graph.bottom() + 7, 56, 24), Qt::AlignHCenter,
                         QString::number(t - endTime, 'f', 0) + " c");
    }
    painter.setPen(QColor("#9eafc4"));
    painter.drawText(QRectF(graph.left() - 55, 2, 150, 20), Qt::AlignLeft, "Напряжение, В");
    painter.drawText(QRectF(graph.right() - 110, graph.bottom() + 31, 110, 18), Qt::AlignRight, "Время");

    painter.save();
    painter.setClipRect(graph);
    if (minV < 0 && maxV > 0) {
        painter.setPen(QPen(QColor("#71839b"), 1, Qt::DashLine));
        painter.drawLine(QPointF(graph.left(), toY(0)), QPointF(graph.right(), toY(0)));
    }

    auto drawTrace = [&](bool channel0, const QColor &color) {
        QPainterPath path;
        bool begun = false;
        for (const auto &point : m_points) {
            if (point.timeSeconds < startTime) continue;
            QPointF pt(toX(point.timeSeconds), toY(channel0 ? point.ain0 : point.ain1));
            if (!begun) { path.moveTo(pt); begun = true; }
            else path.lineTo(pt);
        }
        if (begun) {
            painter.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter.drawPath(path);
        }
    };
    drawTrace(true, QColor("#5bdaac"));
    drawTrace(false, QColor("#73abf7"));
    painter.restore();

    if (m_points.isEmpty()) {
        painter.setPen(QColor("#8ea0b7"));
        QFont f = painter.font(); f.setPointSize(12); painter.setFont(f);
        painter.drawText(graph, Qt::AlignCenter, "Нет измерений — подключите плату или включите демонстрацию");
    }
}
