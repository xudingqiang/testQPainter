#include <QApplication>
#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QVector2D>
#include <array>

class CubicBezierWidget : public QWidget {
public:
    explicit CubicBezierWidget(QWidget *parent = nullptr) : QWidget(parent) {
        resize(760, 500);
        setWindowTitle("Qt 三阶贝塞尔曲线（拖拽控制点 / 滚轮调节 t 值）");
        setMouseTracking(true);

        // 初始化 4 个控制点 (P0: 起点, P1/P2: 控制手柄, P3: 终点)
        m_pts = {
            QPointF(120, 380),
            QPointF(200, 100),
            QPointF(560, 100),
            QPointF(640, 380)
        };
    }

protected:
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            const QPointF pos = event->position();
            for (int i = 0; i < 4; ++i) {
                double dist = QVector2D(pos - m_pts[i]).length();
                if (dist <= 14.0) {
                    m_dragIndex = i;
                    setCursor(Qt::ClosedHandCursor);
                    update();
                    break;
                }
            }
        }
        QWidget::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        const QPointF pos = event->position();
        if (m_dragIndex >= 0 && (event->buttons() & Qt::LeftButton)) {
            // 限制控制点在窗口可视区域内
            m_pts[m_dragIndex] = QPointF(
                qBound(20.0, pos.x(), width() - 20.0),
                qBound(20.0, pos.y(), height() - 20.0)
                );
            update();
        } else {
            // 更新悬停高亮索引
            int hover = -1;
            for (int i = 0; i < 4; ++i) {
                if (QVector2D(pos - m_pts[i]).length() <= 14.0) {
                    hover = i;
                    break;
                }
            }
            if (hover != m_hoverIndex) {
                m_hoverIndex = hover;
                setCursor(m_hoverIndex >= 0 ? Qt::OpenHandCursor : Qt::ArrowCursor);
                update();
            }
        }
        QWidget::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && m_dragIndex >= 0) {
            m_dragIndex = -1;
            setCursor(m_hoverIndex >= 0 ? Qt::OpenHandCursor : Qt::ArrowCursor);
            update();
        }
        QWidget::mouseReleaseEvent(event);
    }

    // 滚轮微调参数 t ∈ [0.0, 1.0]，观察切线与德卡斯特里奥插值变化
    void wheelEvent(QWheelEvent *event) override {
        double delta = (event->angleDelta().y() > 0) ? 0.02 : -0.02;
        m_t = qBound(0.0, m_t + delta, 1.0);
        update();
    }

    void paintEvent(QPaintEvent *event) override {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        // 1. 深色背景
        painter.fillRect(rect(), QColor("#141820"));

        // 2. 绘制控制多边形 (P0 - P1 - P2 - P3 虚线)
        QPen polyPen(QColor("#6e7681"), 1.5, Qt::DashLine);
        painter.setPen(polyPen);
        for (int i = 0; i < 3; ++i) {
            painter.drawLine(m_pts[i], m_pts[i + 1]);
        }

        // 3. 计算德卡斯特里奥多层插值点（用于展示构造过程与切线）
        const QPointF q0 = lerp(m_pts[0], m_pts[1], m_t);
        const QPointF q1 = lerp(m_pts[1], m_pts[2], m_t);
        const QPointF q2 = lerp(m_pts[2], m_pts[3], m_t);

        const QPointF r0 = lerp(q0, q1, m_t);
        const QPointF r1 = lerp(q1, q2, m_t);

        const QPointF bt = lerp(r0, r1, m_t); // 曲线上的点 B(t)

        // 第一层插值连线 (Q0 - Q1 - Q2)
        painter.setPen(QPen(QColor("#2ea043"), 1.3));
        painter.drawLine(q0, q1);
        painter.drawLine(q1, q2);

        // 4. 绘制完整的三阶贝塞尔曲线
        QPainterPath bezierPath(m_pts[0]);
        bezierPath.cubicTo(m_pts[1], m_pts[2], m_pts[3]);
        painter.setPen(QPen(QColor("#4ea8de"), 3.0));
        painter.drawPath(bezierPath);

        // 5. 绘制 B(t) 处的切线（R0 -> R1 方向，并向两侧适当延伸带箭头）
        QVector2D tangentVec(r1 - r0);
        if (tangentVec.length() > 1e-4f) {
            QVector2D dir = tangentVec.normalized();
            QPointF pStart = bt - (dir * 75.0f).toPointF();
            QPointF pEnd   = bt + (dir * 75.0f).toPointF();

            painter.setPen(QPen(QColor("#f4a261"), 2.0));
            painter.drawLine(pStart, pEnd);

            // 绘制切线正向箭头
            QVector2D normal(-dir.y(), dir.x());
            QPointF arrowLeft  = pEnd - (dir * 10.0f - normal * 5.0f).toPointF();
            QPointF arrowRight = pEnd - (dir * 10.0f + normal * 5.0f).toPointF();
            painter.drawLine(pEnd, arrowLeft);
            painter.drawLine(pEnd, arrowRight);
        }

        // 高亮 R0 - R1 切线段端点与当前曲线点 B(t)
        painter.setBrush(QColor("#f4a261"));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(r0, 3.5, 3.5);
        painter.drawEllipse(r1, 3.5, 3.5);

        painter.setBrush(QColor("#ff6b6b"));
        painter.setPen(QPen(Qt::white, 1.5));
        painter.drawEllipse(bt, 6.0, 6.0);

        // 6. 绘制 4 个可拖拽控制点及坐标标签
        for (int i = 0; i < 4; ++i) {
            bool active = (i == m_dragIndex || i == m_hoverIndex);
            double radius = active ? 8.0 : 6.5;

            // 端点 (P0, P3) 用蓝色，控制手柄 (P1, P2) 用紫色区分
            QColor fill = (i == 0 || i == 3) ? QColor("#58a6ff") : QColor("#bc8cff");
            painter.setBrush(fill);
            painter.setPen(QPen(Qt::white, active ? 2.2 : 1.5));
            painter.drawEllipse(m_pts[i], radius, radius);

            painter.setPen(QColor("#e6edf3"));
            QString tag = QString("P%1 (%2, %3)")
                              .arg(i)
                              .arg(qRound(m_pts[i].x()))
                              .arg(qRound(m_pts[i].y()));
            painter.drawText(m_pts[i] + QPointF(10, -10), tag);
        }

        // 7. 左上角操作提示与参数状态
        painter.setPen(QColor("#c9d1d9"));
        painter.drawText(16, 24,
                         QString("参数 t = %1 （滚动鼠标滚轮调节 t | 左键拖动控制点 P0~P3）")
                             .arg(m_t, 0, 'f', 2));
        painter.drawText(16, 44,
                         QString("当前曲线点 B(t) = (%1, %2) | 橙色带箭头直线为该点切线")
                             .arg(bt.x(), 0, 'f', 1)
                             .arg(bt.y(), 0, 'f', 1));
    }

private:
    static QPointF lerp(const QPointF &a, const QPointF &b, double t) {
        return a + (b - a) * t;
    }

    std::array<QPointF, 4> m_pts;
    double m_t{0.45};
    int m_dragIndex{-1};
    int m_hoverIndex{-1};
};

// int main(int argc, char *argv[]) {
//     QApplication app(argc, argv);
//     CubicBezierWidget w;
//     w.show();
//     return app.exec();
// }
