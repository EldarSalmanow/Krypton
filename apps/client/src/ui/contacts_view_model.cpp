#include <krypton/client/ui/contacts_view_model.h>

#include <krypton/client/services/session_service.h>
#include <krypton/client/ui/session_worker.h>


namespace krypton::client::ui {

    ContactsViewModel::ContactsViewModel(
        SessionWorker &worker
    ) : worker_(worker) {
        connect(worker.Session(), &services::SessionService::ContactsChanged, this, &ContactsViewModel::OnContactsChanged);

        connect(worker.Session(), &services::SessionService::InviteSent, this, [this] (const std::string &login) {
            Q_EMIT inviteSent(QString::fromStdString(login));
        });
    }

    auto ContactsViewModel::Items() const -> QVariantList {
        return contacts_;
    }

    auto ContactsViewModel::Invites() const -> QVariantList {
        return invites_;
    }

    auto ContactsViewModel::OnContactsChanged(
        const network::ContactList &list
    ) -> void {
        contacts_.clear();
        invites_.clear();

        for (const auto &contact : list.contacts) {
            contacts_.append(QVariantMap{
                {"id", QString::fromStdString(contact.user_id())},
                {"login", QString::fromStdString(contact.login())}
            });
        }

        for (const auto &invite : list.invites) {
            invites_.append(QVariantMap{
                {"id", QString::fromStdString(invite.id())},
                {"login", QString::fromStdString(invite.from_login())}
            });
        }

        Q_EMIT contactsChanged();
    }

    void ContactsViewModel::createInvite(
        QString login
    ) {
        worker_.Execute([login] (services::SessionService &session) {
            if (auto *contacts = session.Contacts()) {
                contacts->CreateInvite(login.trimmed().toStdString());
            }
        });
    }

    void ContactsViewModel::respondToInvite(
        QString id,
        bool accept
    ) {
        worker_.Execute([id, accept] (services::SessionService &session) {
            if (auto *contacts = session.Contacts()) {
                contacts->RespondToInvite(id.toStdString(), accept);
            }
        });
    }

    void ContactsViewModel::deleteContact(
        QString user
    ) {
        worker_.Execute([user] (services::SessionService &session) {
            if (auto *contacts = session.Contacts()) {
                contacts->DeleteContact(user.toStdString());
            }
        });
    }

} // namespace krypton::client::ui
