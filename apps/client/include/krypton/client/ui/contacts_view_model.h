#ifndef KRYPTON_CLIENT_CONTACTS_VIEW_MODEL_H
#define KRYPTON_CLIENT_CONTACTS_VIEW_MODEL_H

#include <QObject>
#include <QtQml/qqmlregistration.h>
#include <QVariantList>


namespace krypton::client::network {

    struct ContactList;

}

namespace krypton::client::ui {

    class SessionWorker;

    class ContactsViewModel : public QObject {
        Q_OBJECT
        QML_ELEMENT
        QML_UNCREATABLE("Created by the application")

        Q_PROPERTY(QVariantList items READ Items NOTIFY contactsChanged)
        Q_PROPERTY(QVariantList invites READ Invites NOTIFY contactsChanged)

    public:
        explicit ContactsViewModel(
            SessionWorker &worker
        );

    public:
        auto Items() const -> QVariantList;

        auto Invites() const -> QVariantList;

        Q_INVOKABLE void createInvite(
            QString login
        );

        Q_INVOKABLE void respondToInvite(
            QString id,
            bool accept
        );

        Q_INVOKABLE void deleteContact(
            QString user
        );

    Q_SIGNALS:
        void contactsChanged();

        void inviteSent(
            QString login
        );

    private:
        auto OnContactsChanged(
            const network::ContactList &list
        ) -> void;

    private:
        SessionWorker &worker_;
        QVariantList contacts_;
        QVariantList invites_;
    };

} // namespace krypton::client::ui

#endif //KRYPTON_CLIENT_CONTACTS_VIEW_MODEL_H
