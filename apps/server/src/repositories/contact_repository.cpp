#include <krypton/repositories/contact_repository.h>
#include <krypton/server/error.h>

namespace krypton::server::repositories {

    namespace {

        auto ReadContact(const pqxx::row_ref &row) -> ContactRelation {
            return  ContactRelation {
                .request_id = row["id"].as<std::string>(),
                .requester = {
                    .id = row["requester"].as<std::string>(),
                    .login = row["requester_login"].as<std::string>()
                },
                .recipient = {
                    .id = row["recipient"].as<std::string>(),
                    .login = row["recipient_login"].as<std::string>()
                },
                .accepted = row["accepted"].as<bool>()
            };
        }

    } // namespace

    ContactRepository::ContactRepository(
        std::shared_ptr<storage::IPostgresStorage> storage
    ) : IRepository(std::move(storage)) {}

    auto ContactRepository::Request(const User &user, const std::string &login) -> std::string {
        return storage_->Transaction([&](pqxx::work &tx) {
            const auto users = tx.exec("SELECT id FROM krypton_users WHERE login = $1", pqxx::params{login});
            if (users.empty()) {
                throw Error(ErrorCode::NotFound, "User not found");
            }
            const auto peer_id = users.front()[0].as<std::string>();
            if (peer_id == user.id) {
                throw Error(ErrorCode::InvalidArgument, "Cannot add yourself as a contact");
            }

            const auto inserted = tx.exec(R"sql(
                INSERT INTO krypton_contacts (requester, recipient) VALUES ($1, $2)
                ON CONFLICT DO NOTHING
            )sql", pqxx::params{user.id, peer_id});
            if (inserted.affected_rows() == 0) {
                throw Error(ErrorCode::AlreadyExists, "Contact or pending request already exists");
            }
            return peer_id;
        });
    }

    auto ContactRepository::Respond(const User &user, const std::string &request_id, bool accept) -> std::string {
        return storage_->Transaction([&](pqxx::work &tx) {
            const auto rows = tx.exec(R"sql(
                SELECT requester FROM krypton_contacts
                WHERE id = $1 AND recipient = $2 AND NOT accepted FOR UPDATE
            )sql", pqxx::params{request_id, user.id});
            if (rows.empty()) {
                throw Error(ErrorCode::NotFound, "Pending contact request not found");
            }

            if (accept) {
                tx.exec("UPDATE krypton_contacts SET accepted = true WHERE id = $1", pqxx::params{request_id});
            } else {
                tx.exec("DELETE FROM krypton_contacts WHERE id = $1", pqxx::params{request_id});
            }
            return rows.front()[0].as<std::string>();
        });
    }

    auto ContactRepository::Remove(const User &user, const std::string &peer_id) -> std::vector<std::string> {
        return storage_->Transaction([&](pqxx::work &tx) {
            const auto contacts = tx.exec(R"sql(
                SELECT id FROM krypton_contacts
                WHERE LEAST(requester, recipient) = LEAST($1::uuid, $2::uuid)
                  AND GREATEST(requester, recipient) = GREATEST($1::uuid, $2::uuid)
                  AND accepted FOR UPDATE
            )sql", pqxx::params{user.id, peer_id});
            if (contacts.empty()) {
                throw Error(ErrorCode::NotFound, "Contact not found");
            }

            const auto contact_id = contacts.front()[0].as<std::string>();
            const auto closed = tx.exec(R"sql(
                UPDATE krypton_chats SET closed = true
                WHERE contact_id = $1 AND NOT closed
                RETURNING id
            )sql", pqxx::params{contact_id});

            tx.exec(
                "DELETE FROM krypton_presence WHERE chat_id IN (SELECT id FROM krypton_chats WHERE contact_id = $1)",
                pqxx::params{contact_id}
            );
            tx.exec("DELETE FROM krypton_contacts WHERE id = $1", pqxx::params{contact_id});

            std::vector<std::string> closed_ids;
            closed_ids.reserve(closed.size());
            for (const auto row : closed) {
                closed_ids.push_back(row[0].as<std::string>());
            }
            return closed_ids;
        });
    }

    auto ContactRepository::List(const User &user) -> std::vector<ContactRelation> {
        const auto rows = storage_->Execute(R"sql(
            SELECT * FROM krypton_contact_details
            WHERE recipient = $1 OR (accepted AND requester = $1)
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
