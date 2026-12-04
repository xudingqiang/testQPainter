#include <QApplication>
#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QtMath>
#include <vector>
#include <deque>
#include <algorithm>
#include <complex>

class FourierVisualizerWidget : public QWidget {
public:
    enum SignalType {
        SquareWave = 0,   // 方波（奇次谐波叠加）
        SawtoothWave = 1, // 锯齿波（全谐波叠加）
        CompositeWave = 2 // 多频正弦复合信号
    };

    explicit FourierVisualizerWidget(QWidget *parent = nullptr) : QWidget(parent) {
        resize(860, 560);
        setWindowTitle("QPainter 傅里叶变换可视化（左键切换波形 / 滚轮增减谐波数）");

        rebuildSignalAndDFT();

        connect(&m_timer, &QTimer::timeout, this, [this]() {
            const double dt = (2.0 * M_PI) / static_cast<double>(m_sampleCount);
            m_time += dt;
            if (m_time >= 2.0 * M_PI) {
                m_time -= 2.0 * M_PI;
            }
            update();
        });
        m_timer.start(16); // ~60 FPS
    }

protected:
    // 点击画布循环切换信号类型（方波 -> 锯齿波 -> 多频复合波）
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            m_signalType = static_cast<SignalType>((m_signalType + 1) % 3);
            m_waveHistory.clear();
            m_time = 0.0;
            rebuildSignalAndDFT();
            update();
        }
        QWidget::mousePressEvent(event);
    }

    // 滚动鼠标滚轮增减参与合成的谐波数量 N（观察吉布斯现象与逼近精度）
    void wheelEvent(QWheelEvent *event) override {
        int delta = (event->angleDelta().y() > 0) ? 1 : -1;
        m_maxHarmonics = qBound(1, m_maxHarmonics + delta, m_sampleCount / 2);
        update();
    }

    void paintEvent(QPaintEvent *event) override {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        // 1. 深色背景
        painter.fillRect(rect(), QColor("#12161f"));

        const double topAreaHeight = height() * 0.62;
        const QPointF epicycleCenter(width() * 0.24, topAreaHeight * 0.52);
        const double waveStartX = width() * 0.48;

        // 2. 绘制本轮圆周叠加（Epicycles）
        QPointF tip = drawEpicycles(painter, epicycleCenter);

        // 记录末端 Y 坐标（相对于圆心基准线的偏移）到波形历史队列
        m_waveHistory.push_front(tip.y() - epicycleCenter.y());
        const size_t maxPoints = static_cast<size_t>(qMax(100.0, width() - waveStartX - 30.0));
        while (m_waveHistory.size() > maxPoints) {
            m_waveHistory.pop_back();
        }

        // 3. 绘制时域波形基准轴与合成波形曲线
        drawTimeDomainWave(painter, epicycleCenter, tip, waveStartX, topAreaHeight);

        // 4. 绘制下半部分：频域振幅谱（FFT / DFT 柱状图）
        drawFrequencySpectrum(painter, QRectF(36, topAreaHeight + 24, width() - 72, height() - topAreaHeight - 44));

        QPen pen ;
        pen.setColor(QColor(100,200,100));


        QFont font ;
        font.setBold(true);
        font.setItalic(true);
        font.setPointSize(16);

        // 5. 顶部状态栏提示
        painter.setPen(pen);
        painter.setFont(font);

        QString name = (m_signalType == SquareWave) ? "方波 (Square)"
                       : (m_signalType == SawtoothWave) ? "锯齿波 (Sawtooth)"
                                                        : "三频正弦复合波";
        painter.drawText(16, 24,
                         QString("当前信号: %1 | 叠加谐波数: %2 / %3 （左键点击切换信号 · 滚轮增减谐波）")
                             .arg(name)
                             .arg(m_maxHarmonics)
                             .arg(m_sampleCount / 2));
    }

private:
    struct Harmonic {
        int freq;       // 频率索引（支持正负角速度）
        double amp;     // 振幅 |X[k]|
        double phase;   // 相位 atan2(im, re)
    };

    void rebuildSignalAndDFT() {
        std::vector<double> samples(m_sampleCount, 0.0);
        for (int n = 0; n < m_sampleCount; ++n) {
            double t = (2.0 * M_PI * n) / m_sampleCount;
            if (m_signalType == SquareWave) {
                samples[n] = (qSin(t) >= 0.0) ? 75.0 : -75.0;
            } else if (m_signalType == SawtoothWave) {
                samples[n] = 75.0 * (1.0 - 2.0 * (static_cast<double>(n) / m_sampleCount));
            } else {
                samples[n] = 55.0 * qSin(t) + 28.0 * qSin(3.0 * t + 0.6) + 16.0 * qCos(5.0 * t);
            }
        }

        // 计算离散傅里叶变换 X[k]
        m_harmonics.clear();
        m_spectrumMags.assign(m_sampleCount / 2, 0.0);

        for (int k = 0; k < m_sampleCount; ++k) {
            std::complex<double> sum(0.0, 0.0);
            for (int n = 0; n < m_sampleCount; ++n) {
                double angle = -2.0 * M_PI * k * n / m_sampleCount;
                sum += std::complex<double>(samples[n] * std::cos(angle),
                                            samples[n] * std::sin(angle));
            }
            sum /= static_cast<double>(m_sampleCount);

            double amp = std::abs(sum);
            double phase = std::atan2(sum.imag(), sum.real());
            // 将后半段频率映射为负频率（共轭对称）
            int signedFreq = (k <= m_sampleCount / 2) ? k : (k - m_sampleCount);

            if (k > 0 && k < m_sampleCount / 2) {
                // 单边谱振幅用于下方柱状图展示（实信号正负频率能量合并 ×2）
                m_spectrumMags[k] = amp * 2.0;
            }

            if (amp > 0.2) { // 过滤极小浮点噪声
                m_harmonics.push_back({signedFreq, amp, phase});
            }
        }

        // 按振幅从大到小排序，让主圆在最内层旋转
        std::sort(m_harmonics.begin(), m_harmonics.end(),
                  [](const Harmonic &a, const Harmonic &b) { return a.amp > b.amp; });
    }

    QPointF drawEpicycles(QPainter &painter, const QPointF &origin) {
        QPointF cur = origin;
        int used = 0;

        for (const auto &h : m_harmonics) {
            if (qAbs(h.freq) > m_maxHarmonics) continue;
            if (h.freq == 0) continue; // 跳过直流偏置

            QPointF prev = cur;
            double angle = h.freq * m_time + h.phase;
            cur += QPointF(h.amp * std::cos(angle), h.amp * std::sin(angle));

            // 画圆环
            painter.setPen(QPen(QColor(130, 160, 210, 55), 1.1));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(prev, h.amp, h.amp);

            // 画半径旋转向量
            painter.setPen(QPen(QColor("#58a6ff"), 1.5));
            painter.drawLine(prev, cur);
            ++used;
        }

        // 画笔末端高亮点
        painter.setBrush(QColor("#ff6b6b"));
        painter.setPen(QPen(Qt::white, 1.2));
        painter.drawEllipse(cur, 4.0, 4.0);
        return cur;
    }

    void drawTimeDomainWave(QPainter &painter, const QPointF &center,
                            const QPointF &tip, double waveStartX, double areaHeight) {
        // 水平参考中轴线
        painter.setPen(QPen(QColor("#2c3444"), 1.0));
        painter.drawLine(QPointF(waveStartX, center.y()), QPointF(width() - 24, center.y()));
        painter.drawLine(QPointF(waveStartX, 46), QPointF(waveStartX, areaHeight - 10));

        // 从旋转圆末端到波形起点的水平投影引导虚线
        painter.setPen(QPen(QColor("#f4a261"), 1.3, Qt::DashLine));
        painter.drawLine(tip, QPointF(waveStartX, tip.y()));

        // 绘制合成出的时域波形
        if (m_waveHistory.size() > 1) {
            QPainterPath wavePath;
            for (size_t i = 0; i < m_waveHistory.size(); ++i) {
                double px = waveStartX + static_cast<double>(i);
                double py = center.y() + m_waveHistory[i];
                if (i == 0) wavePath.moveTo(px, py);
                else        wavePath.lineTo(px, py);
            }
            painter.setPen(QPen(QColor("#4ea8de"), 2.2));
            painter.drawPath(wavePath);
        }

        painter.setPen(QColor("#8b949e"));
        painter.drawText(QPointF(waveStartX + 8, 56), "时域合成波形 f(t)");
    }

    void drawFrequencySpectrum(QPainter &painter, const QRectF &box) {
        // 外框与背景
        painter.setPen(QPen(QColor("#28303e"), 1.0));
        painter.setBrush(QColor("#171c28"));
        painter.drawRoundedRect(box, 6, 6);

        painter.setPen(QColor("#9aa5b4"));
        painter.drawText(QPointF(box.left() + 12, box.top() + 20),
                         "频域振幅谱 |X[k]| （高亮柱体为当前参与合成的频率分量）");

        const int bins = qMin(32, static_cast<int>(m_spectrumMags.size()) - 1);
        if (bins <= 0) return;

        const double plotLeft = box.left() + 24;
        const double plotRight = box.right() - 20;
        const double plotBottom = box.bottom() - 26;
        const double plotMaxH = box.height() - 56;
        const double barSlotW = (plotRight - plotLeft) / bins;

        // 找最大振幅用于归一化柱高
        double maxMag = 1.0;
        for (int k = 1; k <= bins; ++k) {
            maxMag = qMax(maxMag, m_spectrumMags[k]);
        }

        // 底轴线
        painter.setPen(QPen(QColor("#485266"), 1.2));
        painter.drawLine(QPointF(plotLeft, plotBottom), QPointF(plotRight, plotBottom));

        for (int k = 1; k <= bins; ++k) {
            double ratio = m_spectrumMags[k] / maxMag;
            double barH = ratio * plotMaxH;
            double bx = plotLeft + (k - 1) * barSlotW + barSlotW * 0.2;
            double bw = qMax(4.0, barSlotW * 0.6);

            bool active = (k <= m_maxHarmonics);
            QColor barColor = active ? QColor("#2ea043") : QColor("#303846");
            painter.setPen(Qt::NoPen);
            painter.setBrush(barColor);
            painter.drawRect(QRectF(bx, plotBottom - barH, bw, barH));

            // 频率刻度编号 k
            if (k % 2 == 1 || bins <= 16) {
                painter.setPen(active ? QColor("#c9d1d9") : QColor("#6e7681"));
                painter.drawText(QRectF(bx - 6, plotBottom + 4, bw + 12, 16),
                                 Qt::AlignCenter, QString::number(k));
            }
        }
    }

    QTimer m_timer;
    SignalType m_signalType{SquareWave};
    int m_sampleCount{128};
    int m_maxHarmonics{9};
    double m_time{0.0};

    std::vector<Harmonic> m_harmonics;
    std::vector<double> m_spectrumMags;
    std::deque<double> m_waveHistory;
};

// int main(int argc, char *argv[]) {
//     QApplication app(argc, argv);
//     FourierVisualizerWidget w;
//     w.show();
//     return app.exec();
// }
