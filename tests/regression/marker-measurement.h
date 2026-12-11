#pragma once
#include <QPaintEngine>
#include <QPainter>
#include <QWidget>

// Qt exposes the text, typeface and origin that a widget sends to its paint
// device. Replay the label into this device to check the actual letters and
// position without relying on editor methods or a particular theme color.
class MarkerMeasurement final : public QPaintDevice {
public:
    struct Run { QString text; QFont font; qreal left; qreal width; };
    explicit MarkerMeasurement(QWidget *label) : label_(label) { label_->render(this); }
    QPaintEngine *paintEngine() const override { return &recorder_; }
    QList<Run> runs() const { return recorder_.runs; }
private:
    class Recorder final : public QPaintEngine {
    public:
        Recorder() : QPaintEngine(AllFeatures) {}
        Type type() const override { return User; }
        bool begin(QPaintDevice *) override { return true; }
        bool end() override { return true; }
        void updateState(const QPaintEngineState &) override {}
        void drawPath(const QPainterPath &) override {}
        void drawPixmap(const QRectF &, const QPixmap &, const QRectF &) override {}
        void drawTextItem(const QPointF &start, const QTextItem &item) override
        {
            runs.append({item.text(),item.font(),start.x(),item.width()});
        }
        QList<Run> runs;
    };
    int metric(PaintDeviceMetric metric) const override
    {
        switch (metric) {
        case PdmWidth: return label_->width();
        case PdmHeight: return label_->height();
        case PdmDpiX: case PdmPhysicalDpiX: return label_->logicalDpiX();
        case PdmDpiY: case PdmPhysicalDpiY: return label_->logicalDpiY();
        case PdmDepth: return 32;
        case PdmDevicePixelRatioScaled: return int(devicePixelRatioFScale());
        default: return 1;
        }
    }
    mutable Recorder recorder_;
    QWidget *label_;
};
