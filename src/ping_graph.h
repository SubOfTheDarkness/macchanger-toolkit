#pragma once

#include <QWidget>
#include <QVector>
#include <QPainter>
#include <QColor>
#include <QMouseEvent>
#include <QToolTip>
#include <QPointF>
#include <algorithm>
#include <cmath>

class PingGraph : public QWidget {
    Q_OBJECT

public:
    struct PingPoint {
        double rtt;
        bool isLoss;
    };

    explicit PingGraph(QWidget *parent = nullptr)
        : QWidget(parent)
        , m_enabled(true)
    {
        setMouseTracking(true);
    }

    void addRttPoint(double rtt, bool isLoss = false)
    {
        m_points.append({rtt, isLoss});
        if (m_points.size() > 60) {
            m_points.removeFirst();
        }
        update();
    }

    void clearGraph()
    {
        m_points.clear();
        QToolTip::hideText();
        update();
    }

    void setGraphEnabled(bool enabled)
    {
        m_enabled = enabled;
        if (!enabled) {
            QToolTip::hideText();
        }
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.fillRect(rect(), QColor("#0c0c0c"));

        if (!m_enabled) {
            return;
        }

        constexpr int gridLinesCount = 6;
        const double maxRtt = graphMaxRtt();
        const double cleanStep = maxRtt / gridLinesCount;

        painter.setPen(QPen(QColor("#222222"), 1, Qt::DashLine));
        for (int i = 1; i <= gridLinesCount; ++i) {
            const double currentGridMs = i * cleanStep;
            const int y = height() -
                static_cast<int>(currentGridMs * height() / maxRtt);

            if (y >= 0 && y < height()) {
                painter.drawLine(0, y, width(), y);

                painter.setPen(QColor("#555555"));
                painter.drawText(
                    5, y - 2,
                    QString::number(currentGridMs, 'g', 4) + " ms");
                painter.setPen(QPen(QColor("#222222"), 1, Qt::DashLine));
            }
        }

        if (m_points.isEmpty()) {
            return;
        }

        for (int i = 0; i + 1 < m_points.size(); ++i) {
            const QPointF first = pointPosition(i, maxRtt);
            const QPointF second = pointPosition(i + 1, maxRtt);

            const bool segmentHasLoss =
                m_points.at(i).isLoss || m_points.at(i + 1).isLoss;
            painter.setPen(QPen(
                segmentHasLoss ? QColor("#ff4f4f") : QColor("#00C3FF"),
                2,
                Qt::SolidLine));
            painter.drawLine(first, second);
        }

        for (int i = 0; i < m_points.size(); ++i) {
            const PingPoint &point = m_points.at(i);
            const QPointF position = pointPosition(i, maxRtt);

            const QColor pointColor = point.isLoss
                ? QColor("#ff4f4f")
                : QColor("#00C3FF");
            // Keep loss markers the same compact size as successful replies.
            constexpr qreal radius = 2.5;

            painter.setPen(QPen(QColor("#0c0c0c"), 0.8));
            painter.setBrush(pointColor);
            painter.drawEllipse(position, radius, radius);
        }
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!m_enabled || m_points.isEmpty()) {
            QToolTip::hideText();
            return;
        }

        const double maxRtt = graphMaxRtt();
        const QPointF cursor = event->position();

        int closestIndex = -1;
        double closestDistanceSquared = 12.0 * 12.0;

        for (int i = 0; i < m_points.size(); ++i) {
            const QPointF point = pointPosition(i, maxRtt);
            const double dx = point.x() - cursor.x();
            const double dy = point.y() - cursor.y();
            const double distanceSquared = dx * dx + dy * dy;

            if (distanceSquared < closestDistanceSquared) {
                closestDistanceSquared = distanceSquared;
                closestIndex = i;
            }
        }

        if (closestIndex < 0) {
            QToolTip::hideText();
            return;
        }

        const PingPoint &point = m_points.at(closestIndex);
        const QString details = point.isLoss
            ? QString("Packet %1\nNo response (packet loss)")
                  .arg(closestIndex + 1)
            : QString("Packet %1\nRTT: %2 ms")
                  .arg(closestIndex + 1)
                  .arg(point.rtt, 0, 'f', 2);

        QToolTip::showText(
            event->globalPosition().toPoint(),
            details,
            this);
    }

    void leaveEvent(QEvent *event) override
    {
        QToolTip::hideText();
        QWidget::leaveEvent(event);
    }

private:
    QVector<PingPoint> m_points;
    bool m_enabled;

    double graphMaxRtt() const
    {
        double maxRtt = 10.0;
        double currentMax = 0.0;

        for (const PingPoint &point : m_points) {
            if (!point.isLoss && point.rtt > currentMax) {
                currentMax = point.rtt;
            }
        }

        if (currentMax > 0.0) {
            maxRtt = currentMax;
        }

        const double rawStep = maxRtt / 6.0;
        const double magnitude = std::pow(10.0, std::floor(std::log10(rawStep)));
        const double residual = rawStep / magnitude;

        double cleanStep = 1.0 * magnitude;
        if (residual >= 7.0) {
            cleanStep = 10.0 * magnitude;
        } else if (residual >= 3.0) {
            cleanStep = 5.0 * magnitude;
        } else if (residual >= 1.5) {
            cleanStep = 2.0 * magnitude;
        }

        return cleanStep * 6.0;
    }

    QPointF pointPosition(int index, double maxRtt) const
    {
        const double x = m_points.size() > 1
            ? static_cast<double>(index) * width() / (m_points.size() - 1)
            : width() / 2.0;

        const PingPoint &point = m_points.at(index);
        const double y = point.isLoss
            ? height() - 4.0
            : height() -
                (std::min(point.rtt, maxRtt) * height() / maxRtt);

        return {x, y};
    }
};
