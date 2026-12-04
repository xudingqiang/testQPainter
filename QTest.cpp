#include <QApplication>
#include <QWidget>
#include <QPainter>

class QTest : public QWidget {


    void paintEvent(QPaintEvent *event) override {
        QPen pen ;
        pen.setColor(QColor(100,200,100));
        pen.setStyle(Qt::SolidLine);
        pen.setWidth(6);

        QPainter painter(this);
        painter.setPen(pen);
        //绘制直线
        painter.drawLine(50,350,250,50);

        painter.save();

        QPen pen2 ;
        pen2.setColor(QColor(255,100,100));
        painter.setPen(pen2);
        painter.setBrush(QBrush(QColor(255,200,200)));

        //绘制长方形
        painter.drawRect(50,90,200,200);

        //绘制圆形
        painter.drawEllipse(QPoint(360,90),70,70);

        painter.drawEllipse(360,240,80,80);



        //绘制多边形
        painter.save();
        QPen pen3 ;
        pen3.setColor(QColor(10,10,255));
        painter.setPen(pen3);
        painter.setBrush(QColor(100,100,255));

        QPoint points[] = {QPoint(70,20),QPoint(35,120),QPoint(120,55),QPoint(20,55),QPoint(105,120)};
        painter.drawPolygon(points,5);

        //绘制图片
        painter.drawPixmap(360,20,460,400,QPixmap(":/img/icon_wifi_limit.png"));


    }

};


int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QTest w;
    w.show();
    return app.exec();
}
