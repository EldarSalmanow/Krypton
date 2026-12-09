#pragma once

#include <QByteArray>
#include <QString>

namespace krypton::client {
    struct Message {
        QString name;
        QByteArray data;
        QByteArray preview;
    };
}
