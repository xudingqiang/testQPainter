#include <QApplication>
#include <QWidget>
#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QMouseEvent>
#include <QPainterPath>
#include <QtMath>

class CanvasWidget : public QWidget {
public:
    explicit CanvasWidget(QWidget *parent = nullptr) : QWidget(parent) {
        resize(600, 480);
        setWindowTitle("Qt 2D QPainter 入门");
    }

protected:
    void paintEvent(QPaintEvent *event) override {
        Q_UNUSED(event);
        QPainter painter(this);
        // 开启抗锯齿，让斜线与圆弧边缘更平滑
        painter.setRenderHint(QPainter::Antialiasing, true);

        // 1. 绘制背景
        painter.fillRect(rect(), QColor("#181c24"));

        // 2. 绘制带描边和填充的圆角矩形
        painter.setPen(QPen(QColor("#4ea8de"), 2));
        painter.setBrush(QBrush(QColor("#1e3a5f")));
        painter.drawRoundedRect(40, 40, 180, 100, 12, 12);

        // 3. 坐标变换：移动到中心点后旋转绘制矩形
        painter.save();
        painter.translate(330, 150);
        painter.rotate(25.0);
        painter.setPen(QPen(QColor("#f4a261"), 2));
        painter.setBrush(QColor(244, 162, 97, 80));
        painter.drawRect(-50, -50, 100, 100);
        painter.restore();



        // 4. 绘制文字提示
        painter.setPen(QColor("#e6edf3"));
        painter.drawText(40, 200, "QPainter: 抗锯齿 + 坐标变换示例");

        painter.drawText(40,260,"我是中国人");

        const double cx = width() / 2.0;
        const double cy = height() / 2.0;
        const double scaleX = 40.0; // 1 数学单位 = 40 像素
        const double scaleY = 40.0;

        const double xMin = -cx / scaleX;
        const double xMax =  cx / scaleX;
        const double yMin = -cy / scaleY;
        const double yMax =  cy / scaleY;


        // 画 X 轴与 Y 轴（现在 +Y 确实朝上）
        painter.drawLine(QPointF(xMin, 0.0), QPointF(xMax, 0.0));
        painter.drawLine(QPointF(0.0, yMin), QPointF(0.0, yMax));

        // 画整数刻度短线
        for (int i = qCeil(xMin); i <= qFloor(xMax); ++i) {
            if (i == 0) continue;
            painter.drawLine(QPointF(i, -0.12), QPointF(i, 0.12));
        }
        for (int j = qCeil(yMin); j <= qFloor(yMax); ++j) {
            if (j == 0) continue;
            painter.drawLine(QPointF(-0.12, j), QPointF(0.12, j));
        }

        painter.save();
        painter.drawEllipse(QPoint(m_center.x(),m_center.y()),60,60);
        painter.restore();
    }

    void mousePressEvent(QMouseEvent *event) override {
        qDebug() << "mousePressEvent:   " << event->position() ;
        if (event->button() == Qt::LeftButton) {
            // Qt 5 / Qt 6 兼容写法：event->pos() 返回窗口局部整型坐标
            m_center = event->pos();
            update(); // 标记需要重绘，由事件循环调度 paintEvent()
        } else if (event->button() == Qt::RightButton) {
            // 右键重置圆心到窗口正中心
            m_center = QPointF(width() / 2.0, height() / 2.0);
            update();
        }
        QWidget::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override{
        qDebug() << "mouseMoveEvent:   " << event->position() ;
        m_center = event->pos();
        update();
        QWidget::mouseMoveEvent(event);
    }




private:
    QPointF m_center; // 圆心坐标状态
    double m_radius;  // 圆半径
};


int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    CanvasWidget w;
    w.show();
    return app.exec();
}
