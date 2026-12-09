#pragma once

#include <krypton/client/models/ui_types.h>
#include <krypton/core/protocols/payload_codec.h>

#include <QUrl>
#include <stop_token>

namespace krypton::client {

    auto ReadAttachment(const QUrl &url, std::stop_token stop) -> Message;
    auto ReadMessage(core::PayloadView payload) -> Message;

}
