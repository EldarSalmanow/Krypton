#pragma once

#include <krypton/api/transfer.h>

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <span>
#include <stop_token>

namespace krypton::client {

    class Codec {
    public:
        struct Message {
            QString name;
            QByteArray data;
        };

        using Progress = std::function<void(double)>;

        static auto Read(const QUrl &file, std::stop_token stop) -> Message;
        static auto Preview(const Message &message) -> QByteArray;
        static auto Encrypt(const Message &message, const api::v1::CipherSettings &settings,
                            std::span<const std::uint8_t> key, const Progress &progress,
                            std::stop_token stop) -> api::CipherPacket;
        static auto Decrypt(api::CipherPacket packet, const api::v1::CipherSettings &settings,
                            std::span<const std::uint8_t> key, const Progress &progress,
                            std::stop_token stop) -> Message;
    };

}
