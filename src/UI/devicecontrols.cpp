#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QHeaderView>
#include <QMessageBox>
#include <QPainter>
#include <QTableWidget>

#include <algorithm>

void MainWindow::setupDeviceControls()
{
    audioTab = new QWidget;
    audioTab->setObjectName("audioTab");
    auto *audioLayout = new QVBoxLayout(audioTab);
    audioLayout->addStretch();
    ui->tabWidget->addTab(audioTab, tr("Audio"));

    auto *deviceDetails = new QVBoxLayout;
    deviceDetails->setSpacing(2);
    ui->horizontalLayout_20->removeWidget(ui->deviceinfovalueLabel);
    ui->horizontalLayout_20->setAlignment(ui->deviceinfoLabel, Qt::AlignTop);
    deviceDetails->addWidget(ui->deviceinfovalueLabel);
    connectionStatus = new QLabel;
    connectionStatus->setObjectName("connectionStatus");
    deviceDetails->addWidget(connectionStatus);
    ui->horizontalLayout_20->insertLayout(1, deviceDetails);

    batteryDetails = new QLabel;
    batteryDetails->setObjectName("batteryDetails");
    ui->verticalLayout_12->addWidget(batteryDetails);

    auto addRow = [this](Capability capability, QBoxLayout *layout, const QString &title,
                         QWidget *control) {
        auto *frame = new QFrame;
        frame->setFrameShape(QFrame::StyledPanel);
        auto *row = new QHBoxLayout(frame);
        auto *label = new QLabel(title + ':');
        label->setFont(ui->lightLabel->font());
        label->setWordWrap(true);
        label->setFixedWidth(ui->lightLabel->minimumWidth());
        label->setBuddy(control);
        row->addWidget(label);
        row->addWidget(control, 1);
        layout->insertWidget(qMax(0, layout->count() - 1), frame);
        deviceControlRows.insert(capability, frame);
    };

    lightColorButton = new QPushButton(tr("Choose color"));
    lightColorButton->setObjectName("lightColorButton");
    lightColorButton->setLayoutDirection(Qt::RightToLeft);
    addRow(Capability::LIGHT_COLOR, ui->verticalLayout_7, tr("LED color"), lightColorButton);
    connect(lightColorButton, &QPushButton::clicked, this, [this] {
        if (!selectedDevice)
            return;

        const QString vendor = selectedDevice->id_vendor;
        const QString product = selectedDevice->id_product;
        const QColor saved("#" + selectedDevice->additionalSettings.value(Capability::LIGHT_COLOR));
        QColorDialog dialog(saved.isValid() ? saved : QColor(Qt::white), this);
        dialog.setWindowTitle(tr("LED color"));
        const auto sameDevice = [this, vendor, product] {
            return selectedDevice && selectedDevice->id_vendor == vendor && selectedDevice->id_product == product;
        };
        connect(&dialog, &QColorDialog::currentColorChanged, this, [this, sameDevice](const QColor &color) {
            if (sameDevice())
                showLightColor(color);
        });
        const bool accepted = dialog.exec() == QDialog::Accepted;
        if (!sameDevice())
            return;

        const QColor color = dialog.selectedColor();
        if (accepted && color.isValid() && applyDeviceSetting(Capability::LIGHT_COLOR, color.name().mid(1))) {
            ui->onlightButton->setChecked(true);
            ui->offlightButton->setChecked(false);
        }
        if (sameDevice())
            showLightColor(QColor("#" + selectedDevice->additionalSettings.value(Capability::LIGHT_COLOR)));
    });

    sidetoneStatus = new QLabel;
    sidetoneStatus->setTextFormat(Qt::PlainText);
    sidetoneStatus->setObjectName("sidetoneStatus");
    addRow(Capability::SIDETONE_STATUS, ui->verticalLayout_7, tr("Current sidetone"), sidetoneStatus);

    auto addMode = [this, &addRow](Capability capability, QBoxLayout *layout, const QString &title,
                                   const QStringList &items, const char *name) {
        auto *mode = new QComboBox;
        mode->setObjectName(name);
        mode->setPlaceholderText(tr("Select a mode"));
        mode->addItems(items);
        deviceModes.insert(capability, mode);
        addRow(capability, layout, title, mode);
        connect(mode, &QComboBox::activated, this, [this, capability, mode](int index) {
            if (!selectedDevice)
                return;
            const QString previous = selectedDevice->additionalSettings.value(capability);
            if (!applyDeviceSetting(capability, QString::number(index)))
                mode->setCurrentIndex(previous.isEmpty() ? -1 : previous.toInt());
        });
    };

    addMode(Capability::ANC, audioLayout, tr("Noise control"),
            {tr("Off"), tr("Noise cancelling"), tr("Ambient sound")}, "ancMode");
    addMode(Capability::ANC_STARTUP_MODE, audioLayout, tr("Noise control at power-on"),
            {tr("Off"), tr("Noise cancelling"), tr("Ambient sound"), tr("Last used mode")},
            "ancStartupMode");

    auto *buttonModes = new QWidget;
    auto *modeLayout = new QVBoxLayout(buttonModes);
    modeLayout->setContentsMargins(0, 0, 0, 0);
    const QList<QPair<QString, QString>> modes = {
        {"off", tr("Off")}, {"anc", tr("Noise cancelling")}, {"ambient", tr("Ambient sound")},
    };
    for (const auto &[id, name] : modes) {
        auto *checkBox = new QCheckBox(name);
        checkBox->setObjectName("ancButtonMode_" + id);
        ancButtonModes.insert(id, checkBox);
        modeLayout->addWidget(checkBox);
    }
    auto *applyModes = new QPushButton(tr("Apply"));
    applyModes->setObjectName("applyAncButtonModes");
    modeLayout->addWidget(applyModes);
    addRow(Capability::ANC_BUTTON_MODES, audioLayout, tr("Noise control button"), buttonModes);
    for (auto *checkBox : std::as_const(ancButtonModes)) {
        connect(checkBox, &QCheckBox::toggled, this, [this, applyModes] {
            applyModes->setEnabled(std::any_of(ancButtonModes.cbegin(), ancButtonModes.cend(),
                                               [](const auto *box) { return box->isChecked(); }));
        });
    }
    applyModes->setEnabled(false);
    connect(applyModes, &QPushButton::clicked, this, [this, modes] {
        QStringList enabled;
        for (const auto &[id, name] : modes) {
            if (ancButtonModes.value(id)->isChecked())
                enabled.append(id);
        }
        applyDeviceSetting(Capability::ANC_BUTTON_MODES, enabled.join(','));
    });

    auto *volume = new QWidget;
    auto *volumeLayout = new QVBoxLayout(volume);
    volumeLayout->setContentsMargins(0, 0, 0, 0);
    volumeStatus = new QLabel;
    volumeStatus->setObjectName("volumeStatus");
    volumeLayout->addWidget(volumeStatus);
    auto *volumeActions = new QHBoxLayout;
    headsetVolume = new QSpinBox;
    headsetVolume->setObjectName("headsetVolume");
    headsetVolume->setRange(-1, 128);
    headsetVolume->setSpecialValueText(tr("Unset"));
    auto *applyVolume = new QPushButton(tr("Apply"));
    applyVolume->setObjectName("applyHeadsetVolume");
    volumeActions->addWidget(headsetVolume, 1);
    volumeActions->addWidget(applyVolume);
    volumeLayout->addLayout(volumeActions);
    addRow(Capability::HEADSET_VOLUME, audioLayout, tr("Headset volume"), volume);
    connect(headsetVolume, &QSpinBox::valueChanged, this, [applyVolume](int value) {
        applyVolume->setEnabled(value >= 0);
    });
    applyVolume->setEnabled(false);
    connect(applyVolume, &QPushButton::clicked, this, [this] {
        if (applyDeviceSetting(Capability::HEADSET_VOLUME, QString::number(headsetVolume->value()))
            && selectedDevice->readableCapabilities.contains(Capability::HEADSET_VOLUME)) {
            updateGUI();
        }
    });

    auto *editEq = new QPushButton(tr("Edit bands…"));
    editEq->setObjectName("editParametricEqualizer");
    addRow(Capability::PARAMETRIC_EQUALIZER, ui->verticalLayout_8, tr("Parametric equalizer"), editEq);
    connect(editEq, &QPushButton::clicked, this, &MainWindow::editParametricEqualizer);

    addMode(Capability::NOISE_FILTER, ui->verticalLayout_9, tr("Microphone noise filter"),
            {tr("Off"), tr("Low"), tr("High")}, "microphoneNoiseFilter");
    microphoneAttachment = new QLabel;
    microphoneAttachment->setObjectName("microphoneAttachment");
    addRow(Capability::MICROPHONE_ATTACHMENT_STATUS, ui->verticalLayout_9,
           tr("Boom microphone"), microphoneAttachment);
    microphoneMute = new QLabel;
    microphoneMute->setObjectName("microphoneMute");
    addRow(Capability::MICROPHONE_MUTE_STATUS, ui->verticalLayout_9,
           tr("Microphone mute"), microphoneMute);
}

bool MainWindow::applyDeviceSetting(Capability capability, const QString &value)
{
    const Action action = API.applyDeviceSetting(capability, value);
    if (!action.success) {
        QMessageBox::warning(this, tr("Headset setting failed"),
                             action.error_message.isEmpty()
                                 ? tr("HeadsetControl could not apply this setting.")
                                 : action.error_message);
    }
    return action.success;
}

void MainWindow::showLightColor(const QColor &color)
{
    if (!color.isValid()) {
        lightColorButton->setIcon(QIcon());
        lightColorButton->setText(tr("Choose color"));
        return;
    }

    constexpr int labelGap = 8;
    const QSize size(24 + labelGap, 16);
    lightColorButton->setIconSize(size);
    const qreal scale = lightColorButton->devicePixelRatioF();
    QPixmap swatch(size * scale);
    swatch.setDevicePixelRatio(scale);
    swatch.fill(Qt::transparent);
    QPainter painter(&swatch);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QColor(Qt::gray));
    painter.setBrush(color);
    const QRectF colorRect = QRectF(QPointF(), size).adjusted(labelGap + 0.5, 0.5, -0.5, -0.5);
    painter.drawRoundedRect(colorRect, 3, 3);
    painter.end();
    lightColorButton->setIcon(QIcon(swatch));
    lightColorButton->setText(tr("Change color"));
}

void MainWindow::loadDeviceControls()
{
    const auto &capabilities = selectedDevice->capabilities;
    for (auto row = deviceControlRows.cbegin(); row != deviceControlRows.cend(); ++row) {
        const Capability capability = row.key();
        const bool available = capabilities.contains(capability)
            || (capability == Capability::SIDETONE_STATUS
                && (selectedDevice->readableCapabilities.contains(Capability::SIDETONE)
                    || selectedDevice->currentSidetone >= 0));
        row.value()->setVisible(available);
        if (!available)
            continue;

        const int tab = ui->tabWidget->indexOf(row.value()->parentWidget());
        ui->tabWidget->setTabVisible(tab, true);
        ui->tabWidget->setTabEnabled(tab, true);
    }

    const auto &saved = selectedDevice->additionalSettings;
    for (auto mode = deviceModes.cbegin(); mode != deviceModes.cend(); ++mode) {
        const QString value = saved.value(mode.key());
        mode.value()->setCurrentIndex(value.isEmpty() ? -1 : value.toInt());
    }
    const auto modes = saved.value(Capability::ANC_BUTTON_MODES).split(',');
    for (auto mode = ancButtonModes.cbegin(); mode != ancButtonModes.cend(); ++mode)
        mode.value()->setChecked(modes.contains(mode.key()));

    const QString savedVolume = saved.value(Capability::HEADSET_VOLUME);
    headsetVolume->setValue(selectedDevice->currentVolume >= 0 ? selectedDevice->currentVolume
                            : savedVolume.isEmpty() ? -1 : savedVolume.toInt());
    showLightColor(QColor("#" + saved.value(Capability::LIGHT_COLOR)));
    refreshDeviceStatus();
}

void MainWindow::refreshDeviceStatus()
{
    if (!selectedDevice)
        return;

    const QString unavailable = tr("Unavailable");
    const Battery &battery = selectedDevice->battery;
    connectionStatus->setText(selectedDevice->isConnected() ? tr("Headset connected")
                                                           : tr("Headset offline or unavailable"));

    QStringList details;
    if (battery.voltageMv >= 0)
        details.append(tr("%1 mV").arg(battery.voltageMv));
    if (battery.timeToFull >= 0)
        details.append(tr("%1 min to full").arg(battery.timeToFull));
    if (battery.timeToEmpty >= 0)
        details.append(tr("%1 min remaining").arg(battery.timeToEmpty));
    batteryDetails->setVisible(!details.isEmpty());
    batteryDetails->setText(details.join('\n'));

    const int sidetone = selectedDevice->currentSidetone;
    const QString &name = selectedDevice->sidetoneName;
    sidetoneStatus->setText(sidetone < 0 ? unavailable : name.isEmpty()
        ? tr("%1 / 128").arg(sidetone) : tr("%1 (%2 / 128)").arg(name).arg(sidetone));

    const int volume = selectedDevice->currentVolume;
    volumeStatus->setVisible(volume >= 0
        || selectedDevice->readableCapabilities.contains(Capability::HEADSET_VOLUME));
    volumeStatus->setText(volume < 0 ? unavailable : tr("Current level %1 / 128").arg(volume));
    const int attached = selectedDevice->microphoneAttached;
    const int muted = selectedDevice->microphoneMuted;
    microphoneAttachment->setText(attached < 0 ? unavailable : attached ? tr("Attached") : tr("Detached"));
    microphoneMute->setText(muted < 0 ? unavailable : muted ? tr("Muted") : tr("Unmuted"));
}

void MainWindow::editParametricEqualizer()
{
    if (!selectedDevice)
        return;

    const QString vendor = selectedDevice->id_vendor;
    const QString product = selectedDevice->id_product;
    const QJsonObject metadata = selectedDevice->parametricEqualizer;
    const int graphicBands = selectedDevice->equalizer.bands_number;
    const int maxBands = qBound(1, metadata["bands"].toInt(graphicBands > 0 ? graphicBands : 10), 128);
    const QJsonObject frequency = metadata["frequency"].toObject();
    const QJsonObject gain = metadata["gain"].toObject();
    const QJsonObject qFactor = metadata["q_factor"].toObject();
    QStringList supportedTypes;
    const auto types = metadata["filter_types"].toArray();
    for (const auto &type : types)
        supportedTypes.append(type.toString());
    if (supportedTypes.isEmpty())
        supportedTypes = API.parametricFilterTypes();

    const QList<QPair<QString, QString>> filterTypes = {
        {"peaking", tr("Peaking")}, {"lowshelf", tr("Low shelf")}, {"lowpass", tr("Low pass")},
        {"highshelf", tr("High shelf")}, {"highpass", tr("High pass")}, {"notch", tr("Notch")},
    };
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Parametric equalizer"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *bands = new QTableWidget(0, 4);
    bands->setObjectName("parametricEqualizerBands");
    bands->setHorizontalHeaderLabels({tr("Frequency (Hz)"), tr("Gain (dB)"), tr("Q factor"), tr("Filter")});
    bands->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    bands->setSelectionMode(QAbstractItemView::SingleSelection);
    bands->setSelectionBehavior(QAbstractItemView::SelectRows);
    layout->addWidget(bands);

    auto addBand = [&](int hz, double db, double q, const QString &filter) {
        const int row = bands->rowCount();
        bands->insertRow(row);
        auto *freqInput = new QSpinBox;
        freqInput->setRange(frequency["min"].toInt(20), frequency["max"].toInt(20000));
        freqInput->setValue(hz);
        auto *gainInput = new QDoubleSpinBox;
        gainInput->setDecimals(2);
        gainInput->setRange(gain["min"].toDouble(-24), gain["max"].toDouble(24));
        gainInput->setSingleStep(gain["step"].toDouble(0.5));
        gainInput->setValue(db);
        auto *qInput = new QDoubleSpinBox;
        qInput->setDecimals(4);
        qInput->setRange(qFactor["min"].toDouble(0.01), qFactor["max"].toDouble(20));
        qInput->setSingleStep(0.1);
        qInput->setValue(q);
        auto *typeInput = new QComboBox;
        for (const auto &[id, name] : filterTypes) {
            if (supportedTypes.isEmpty() || supportedTypes.contains(id))
                typeInput->addItem(name, id);
        }
        const int typeIndex = typeInput->findData(filter);
        typeInput->setCurrentIndex(qMax(0, typeIndex));
        bands->setCellWidget(row, 0, freqInput);
        bands->setCellWidget(row, 1, gainInput);
        bands->setCellWidget(row, 2, qInput);
        bands->setCellWidget(row, 3, typeInput);
    };

    const QString saved = selectedDevice->additionalSettings.value(Capability::PARAMETRIC_EQUALIZER);
    if (saved.isEmpty()) {
        const QList<int> frequencies = {31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
        for (int i = 0; i < maxBands; ++i)
            addBand(frequencies.value(i, 1000), gain["base"].toDouble(0), 1, "peaking");
    } else {
        for (const QString &serialized : saved.split(';')) {
            const QStringList band = serialized.split(',');
            if (band.size() == 4 && bands->rowCount() < maxBands)
                addBand(band[0].toInt(), band[1].toDouble(), band[2].toDouble(), band[3]);
        }
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Apply"));
    auto *add = buttons->addButton(tr("Add band"), QDialogButtonBox::ActionRole);
    auto *remove = buttons->addButton(tr("Remove band"), QDialogButtonBox::ActionRole);
    auto updateButtons = [=] {
        add->setEnabled(bands->rowCount() < maxBands);
        remove->setEnabled(bands->currentRow() >= 0);
    };
    connect(bands, &QTableWidget::itemSelectionChanged, &dialog, updateButtons);
    connect(add, &QPushButton::clicked, &dialog, [&] {
        addBand(1000, gain["base"].toDouble(0), 1, "peaking");
        bands->selectRow(bands->rowCount() - 1);
        updateButtons();
    });
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        bands->removeRow(bands->currentRow());
        updateButtons();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!selectedDevice || selectedDevice->id_vendor != vendor || selectedDevice->id_product != product) {
            dialog.reject();
            return;
        }

        QStringList values;
        for (int row = 0; row < bands->rowCount(); ++row) {
            const auto *freq = qobject_cast<QSpinBox *>(bands->cellWidget(row, 0));
            const auto *db = qobject_cast<QDoubleSpinBox *>(bands->cellWidget(row, 1));
            const auto *q = qobject_cast<QDoubleSpinBox *>(bands->cellWidget(row, 2));
            const auto *filter = qobject_cast<QComboBox *>(bands->cellWidget(row, 3));
            values.append(QString("%1,%2,%3,%4").arg(freq->value()).arg(db->value())
                              .arg(q->value()).arg(filter->currentData().toString()));
        }
        if (applyDeviceSetting(Capability::PARAMETRIC_EQUALIZER,
                               values.isEmpty() ? QStringLiteral("reset") : values.join(';'))) {
            ui->equalizerPresetcomboBox->setCurrentIndex(-1);
            dialog.accept();
        }
    });
    updateButtons();
    layout->addWidget(buttons);
    dialog.resize(540, 385);
    dialog.exec();
}
