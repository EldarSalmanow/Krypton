#pragma once

#include <krypton/client/models.h>

#include <QUrl>

#include <stop_token>


namespace krypton::client {

    auto ReadFileMessage(const QUrl &file, std::stop_token stop) -> Message;

    auto MakePreview(const Message &message) -> QByteArray;

} // namespace krypton::client
