#include <krypton/repositories/chat_repository.h>
#include <krypton/repositories/contact_repository.h>
#include <krypton/server/validation.h>


namespace krypton::server::repositories {
    namespace {
        auto ReadContact(
            const pqxx::row_ref &row
        ) -> ContactRelation {
            return {
                row["id"].as<std::string>(),
                { row["requester"].as<std::string>(), row["requester_login"].as<std::string>() },
                { row["recipient"].as<std::string>(), row["recipient_login"].as<std::string>() },
                row["accepted"].as<bool>()
            };
        }

        auto LoadContact(
            pqxx::work &tx,
            const std::string &id
        ) -> ContactRelation {
            const auto rows = tx.exec("SELECT * FROM krypton_contact_details WHERE id = $1", pqxx::params{id});
            return ReadContact(rows.one_row_ref());
        }

        auto FindTarget(
            pqxx::work &tx,
            const std::string &target
        ) -> std::string {
            if (IsUuid(target)) {
                const auto users = tx.exec("SELECT id FROM krypton_users WHERE id = $1", pqxx::params{target});
                if (!users.empty()) {
                    return users.front()[0].as<std::string>();
                }
            }
            const auto rows = tx.exec("SELECT id FROM krypton_users WHERE login = $1", pqxx::params{target});
            if (rows.empty()) {
                throw Error(ErrorCode::NotFound, "User not found");
            }
            return rows.front()[0].as<std::string>();
        }
    } // namespace

    ContactRepository::ContactRepository(
        std::shared_ptr<storage::IPostgresStorage> storage
    ) : IRepository(std::move(storage)) {}

    auto ContactRepository::Request(
        const User &user,
        const std::string &target
    ) -> ContactRelation {
        return storage_->Transaction([&](pqxx::work &tx) {
            const auto target_id = FindTarget(tx, target);
            if (target_id == user.id) {
                throw Error(ErrorCode::InvalidArgument, "Cannot add yourself as a contact");
            }

            const auto rows = tx.exec(R"sql(
                INSERT INTO krypton_contacts (requester, recipient) VALUES ($1, $2)
                ON CONFLICT DO NOTHING RETURNING id
            )sql", pqxx::params{user.id, target_id});
            if (rows.empty()) {
                throw Error(ErrorCode::AlreadyExists, "Contact or pending request already exists");
            }
            return LoadContact(tx, rows.front()[0].as<std::string>());
        });
    }

    auto ContactRepository::Respond(
        const User &user,
        const std::string &request_id,
        bool accept
    ) -> ContactRelation {
        return storage_->Transaction([&](pqxx::work &tx) {
            const auto rows = tx.exec(R"sql(
                SELECT id FROM krypton_contacts
                WHERE id = $1 AND recipient = $2 AND NOT accepted FOR UPDATE
            )sql", pqxx::params{request_id, user.id});
            if (rows.empty()) {
                throw Error(ErrorCode::NotFound, "Pending contact request not found");
            }

            const auto relation = LoadContact(tx, request_id);
            if (accept) {
                tx.exec("UPDATE krypton_contacts SET accepted = true WHERE id = $1", pqxx::params{request_id});
            } else {
                tx.exec("DELETE FROM krypton_contacts WHERE id = $1", pqxx::params{request_id});
            }
            return relation;
        });
    }

    auto ContactRepository::Remove(
        const User &user,
        const std::string &target
    ) -> std::pair<ContactRelation, std::vector<ChatRoom>> {
        return storage_->Transaction([&](pqxx::work &tx) {
            const auto target_id = FindTarget(tx, target);
            const auto contacts = tx.exec(R"sql(
                SELECT id FROM krypton_contacts
                WHERE LEAST(requester, recipient) = LEAST($1::uuid, $2::uuid)
                  AND GREATEST(requester, recipient) = GREATEST($1::uuid, $2::uuid)
                  AND accepted FOR UPDATE
            )sql", pqxx::params{user.id, target_id});
            if (contacts.empty()) {
                throw Error(ErrorCode::NotFound, "Contact not found");
            }

            const auto id = contacts.front()[0].as<std::string>();
            auto relation = LoadContact(tx, id);
            auto closed = ChatRepository::CloseForContact(tx, id);
            tx.exec("DELETE FROM krypton_contacts WHERE id = $1", pqxx::params{id});
            return std::pair{std::move(relation), std::move(closed)};
        });
    }

    auto ContactRepository::List(
        const User &user
    ) -> std::vector<ContactRelation> {
        const auto rows = storage_->Execute(R"sql(
            SELECT * FROM krypton_contact_details WHERE $1 IN (requester, recipient)
            ORDER BY requester_login, recipient_login
        )sql", pqxx::params{user.id});
        std::vector<ContactRelation> contacts;
        contacts.reserve(rows.size());
        for (const auto row : rows) {
            contacts.push_back(ReadContact(row));
        }
        return contacts;
    }

} // namespace krypton::server::repositories
