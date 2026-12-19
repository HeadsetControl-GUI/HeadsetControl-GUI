#ifndef VALUESLIDER_H
#define VALUESLIDER_H

#include <QHelpEvent>
#include <QSlider>
#include <QStyleOptionSlider>
#include <QToolTip>
#include <QWheelEvent>

class ValueSlider : public QSlider
{
public:
    explicit ValueSlider(QWidget *parent = nullptr)
        : QSlider(parent)
    {
        connect(this, &QSlider::sliderPressed, this, &ValueSlider::showValue);
        connect(this, &QSlider::sliderMoved, this, &ValueSlider::showValue);
        connect(this, &QSlider::sliderReleased, this, &QToolTip::hideText);
        connect(this, &QSlider::actionTriggered, this, [this](int action) {
            // Handle key and track actions. SliderMove also fires when restoring saved positions.
            if (action != SliderMove && action != SliderNoAction)
                showValue();
        });
    }

    void setValueDisplay(double scale, const QString &suffix = {})
    {
        valueScale = scale;
        valueSuffix = suffix;
    }

    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::ToolTip && isEnabled()
            && handleRect().contains(static_cast<QHelpEvent *>(event)->pos())) {
            showValue();
            return true;
        }
        return QSlider::event(event);
    }

protected:
    void wheelEvent(QWheelEvent *event) override
    {
        QSlider::wheelEvent(event);
        if (event->isAccepted())
            showValue();
    }

private:
    QRect handleRect() const
    {
        QStyleOptionSlider option;
        initStyleOption(&option);
        return style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
    }

    void showValue()
    {
        const QRect handle = handleRect();
        const QString text = locale().toString(sliderPosition() * valueScale, 'g', 6) + valueSuffix;
        QToolTip::showText(mapToGlobal(handle.center()), text, this, isSliderDown() ? QRect() : handle);
    }

    double valueScale = 1;
    QString valueSuffix;
};

#endif // VALUESLIDER_H
