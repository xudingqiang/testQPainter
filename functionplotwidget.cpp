#include <QApplication>
#include <QWidget>
#include <QPainter>
#include <QPen>
#include <QPainterPath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QtMath>
#include <functional>

class FunctionPlotWidget : public QWidget {
public:
    explicit FunctionPlotWidget(QWidget *parent = nullptr)
        : QWidget(parent), m_scale(50.0) {
        resize(760, 520);
        setWindowTitle("Qt 2D 笛卡尔函数绘图控件（滚轮缩放 / 左键拖拽）");
        setMouseTracking(true);

        // 默认绘制函数: y = 2 * sin(x) + 0.5 * cos(3 * x)
        m_func = [](double x) {
            return 2.0 * qSin(x) + 0.5 * qCos(3.0 * x);
        };
    }

    // 支持外部随时更换要绘制的数学函数
    void setFunction(std::function<double(double)> func) {
        m_func = std::move(func);
        update();
    }

protected:
    void showEvent(QShowEvent *event) override {
        if (!m_originInitialized) {
            m_origin = QPointF(width() / 2.0, height() / 2.0);
            m_originInitialized = true;
        }
        QWidget::showEvent(event);
    }

    // 鼠标滚轮：围绕鼠标所在位置进行缩放
    void wheelEvent(QWheelEvent *event) override {
        const QPointF cursor = event->position();
        const QPointF mathBefore = screenToMath(cursor);

        const double factor = (event->angleDelta().y() > 0) ? 1.15 : (1.0 / 1.15);
        m_scale = qBound(10.0, m_scale * factor, 400.0);

        // 保持鼠标指向的数学坐标点在屏幕上的位置不变
        m_origin.setX(cursor.x() - mathBefore.x() * m_scale);
        m_origin.setY(cursor.y() + mathBefore.y() * m_scale);
        update();
    }

    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            m_panning = true;
            m_lastMousePos = event->position();
            setCursor(Qt::ClosedHandCursor);
        } else if (event->button() == Qt::RightButton) {
            // 右键重置视图到中心与默认缩放
            m_scale = 50.0;
            m_origin = QPointF(width() / 2.0, height() / 2.0);
            update();
        }
        QWidget::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        m_hoverPos = event->position();
        if (m_panning && (event->buttons() & Qt::LeftButton)) {
            QPointF delta = m_hoverPos - m_lastMousePos;
            m_origin += delta;
            m_lastMousePos = m_hoverPos;
        }
        update();
        QWidget::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && m_panning) {
            m_panning = false;
            setCursor(Qt::ArrowCursor);
        }
        QWidget::mouseReleaseEvent(event);
    }

    void paintEvent(QPaintEvent *event) override {
        Q_UNUSED(event);
        QPainter painter(this);

        // 1. 填充深色背景
        painter.fillRect(rect(), QColor("#141820"));

        // 计算当前窗口可见的数学坐标边界
        const double xMin = (0.0 - m_origin.x()) / m_scale;
        const double xMax = (width() - m_origin.x()) / m_scale;
        const double yMax = (m_origin.y() - 0.0) / m_scale;
        const double yMin = (m_origin.y() - height()) / m_scale;

        const double majorStep = niceStep(80.0 / m_scale); // 主网格间距约 80px
        const double minorStep = majorStep / 5.0;          // 次网格 5 等分

        // 2. 绘制次网格与主网格（关闭抗锯齿使正交网格线保持锐利）
        painter.setRenderHint(QPainter::Antialiasing, false);
        drawGridLines(painter, xMin, xMax, yMin, yMax, minorStep, QColor("#1e2430"), 1.0);
        drawGridLines(painter, xMin, xMax, yMin, yMax, majorStep, QColor("#2c3545"), 1.0);

        QPen pen ;

        // 3. 绘制 X 轴与 Y 轴（x = 0, y = 0）
        painter.setPen(QPen(QColor("#8b949e"), 1.6));
        if (m_origin.y() >= 0 && m_origin.y() <= height()) {
            painter.drawLine(QPointF(0, m_origin.y()), QPointF(width(), m_origin.y()));
        }
        if (m_origin.x() >= 0 && m_origin.x() <= width()) {
            painter.drawLine(QPointF(m_origin.x(), 0), QPointF(m_origin.x(), height()));
        }

        // 4. 开启抗锯齿绘制刻度数字与函数曲线
        painter.setRenderHint(QPainter::Antialiasing, true);
        drawTickLabels(painter, xMin, xMax, yMin, yMax, majorStep);

        // 在 Y 轴向上的笛卡尔坐标系中绘制函数曲线
        if (m_func) {
            painter.save();
            painter.translate(m_origin);
            painter.scale(m_scale, -m_scale); // 翻转 Y 轴使其向上

            QPainterPath path;
            bool started = false;
            const double dx = 1.5 / m_scale; // 每 1.5 屏幕像素采样一次，保证曲线顺滑

            for (double x = xMin; x <= xMax; x += dx) {
                double y = m_func(x);
                if (!qIsFinite(y) || qAbs(y) > 1e5) {
                    started = false; // 遇到间断点/无穷大时断开路径，避免竖直连线
                    continue;
                }
                if (!started) {
                    path.moveTo(x, y);
                    started = true;
                } else {
                    path.lineTo(x, y);
                }
            }

            QPen curvePen(QColor("#4ea8de"));
            curvePen.setWidthF(2.4);
            curvePen.setCosmetic(true); // 线宽固定为 2.4 屏幕像素，不随 scale 变形
            painter.setPen(curvePen);
            painter.drawPath(path);
            painter.restore();
        }

        // 5. 右上角显示鼠标实时数学坐标
        QPointF mathHover = screenToMath(m_hoverPos);
        painter.setPen(QColor("#c9d1d9"));
        QString hud = QString("坐标: (%1, %2) | 左键拖拽平移 · 滚轮缩放 · 右键复位")
                          .arg(mathHover.x(), 0, 'f', 2)
                          .arg(mathHover.y(), 0, 'f', 2);
        painter.drawText(14, 24, hud);
    }

private:
    QPointF mathToScreen(double mx, double my) const {
        return QPointF(m_origin.x() + mx * m_scale, m_origin.y() - my * m_scale);
    }

    QPointF screenToMath(const QPointF &pt) const {
        return QPointF((pt.x() - m_origin.x()) / m_scale, (m_origin.y() - pt.y()) / m_scale);
    }

    // 计算整齐的刻度步长（1, 2, 5 的 10 的幂次倍）
    static double niceStep(double roughStep) {
        double exponent = std::floor(std::log10(roughStep));
        double fraction = roughStep / std::pow(10.0, exponent);
        double niceFraction = 1.0;
        if (fraction < 1.5)      niceFraction = 1.0;
        else if (fraction < 3.5) niceFraction = 2.0;
        else if (fraction < 7.5) niceFraction = 5.0;
        else                     niceFraction = 10.0;
        return niceFraction * std::pow(10.0, exponent);
    }

    void drawGridLines(QPainter &painter, double xMin, double xMax,
                       double yMin, double yMax, double step,
                       const QColor &color, double lineWidth) {
        QPen pen(color);
        pen.setWidthF(lineWidth);
        painter.setPen(pen);

        const int ixStart = static_cast<int>(std::floor(xMin / step));
        const int ixEnd   = static_cast<int>(std::ceil(xMax / step));
        for (int i = ixStart; i <= ixEnd; ++i) {
            double x = i * step;
            double sx = m_origin.x() + x * m_scale;
            painter.drawLine(QPointF(sx, 0), QPointF(sx, height()));
        }

        const int iyStart = static_cast<int>(std::floor(yMin / step));
        const int iyEnd   = static_cast<int>(std::ceil(yMax / step));
        for (int j = iyStart; j <= iyEnd; ++j) {
            double y = j * step;
            double sy = m_origin.y() - y * m_scale;
            painter.drawLine(QPointF(0, sy), QPointF(width(), sy));
        }
    }

    void drawTickLabels(QPainter &painter, double xMin, double xMax,
                        double yMin, double yMax, double step) {
        painter.setPen(QColor("#9aa5b4"));
        QFont f = font();
        f.setPointSize(9);
        painter.setFont(f);

        // 把刻度文字钳制在可视区域边缘，即使坐标轴移出画面也能看清数值
        const double axisY = qBound(18.0, m_origin.y(), height() - 22.0);
        const double axisX = qBound(38.0, m_origin.x(), width() - 16.0);

        const int ixStart = static_cast<int>(std::floor(xMin / step));
        const int ixEnd   = static_cast<int>(std::ceil(xMax / step));
        for (int i = ixStart; i <= ixEnd; ++i) {
            double val = i * step;
            if (qAbs(val) < step * 1e-6) continue; // 跳过原点 0
            double sx = m_origin.x() + val * m_scale;
            QString label = QString::number(val, 'g', 4);
            painter.drawText(QRectF(sx - 28, axisY + 4, 56, 18), Qt::AlignCenter, label);
        }

        const int iyStart = static_cast<int>(std::floor(yMin / step));
        const int iyEnd   = static_cast<int>(std::ceil(yMax / step));
        for (int j = iyStart; j <= iyEnd; ++j) {
            double val = j * step;
            if (qAbs(val) < step * 1e-6) continue;
            double sy = m_origin.y() - val * m_scale;
            QString label = QString::number(val, 'g', 4);
            painter.drawText(QRectF(axisX - 46, sy - 9, 40, 18),
                             Qt::AlignRight | Qt::AlignVCenter, label);
        }

        // 原点标注 "0"
        painter.drawText(QPointF(m_origin.x() - 14, m_origin.y() + 16), "0");
    }

    std::function<double(double)> m_func;
    QPointF m_origin{380, 260};
    double m_scale{50.0};
    bool m_originInitialized{false};
    bool m_panning{false};
    QPointF m_lastMousePos;
    QPointF m_hoverPos{0, 0};
};

// int main(int argc, char *argv[]) {
//     QApplication app(argc, argv);
//     FunctionPlotWidget w;
//     // 示例：也可换成 tan(x) 测试间断点断开效果
//     // w.setFunction([](double x) { return qTan(x); });
//     w.show();
//     return app.exec();
// }
