#include <krypton/repositories/contact_repository.h>
#include <krypton/server/error.h>

#include <utility>


namespace krypton::server::repositories {

    namespace {

        auto ReadContact(
            const pqxx::row_ref &row
        ) -> ContactRelation {
            return {
                .request_id = row["id"].as<std::string>(),
                .requester = {
                    .id = row["requester_id"].as<std::string>(),
                    .login = row["requester_login"].as<std::string>()
                },
                .recipient = {
                    .id = row["recipient_id"].as<std::string>(),
                    .login = row["recipient_login"].as<std::string>()
                },
                .accepted = row["accepted"].as<bool>()
            };
        }

    } // namespace

    ContactRepository::ContactRepository(
        std::shared_ptr<storage::IPostgresStorage> storage
    ) : IRepository(std::move(storage)) {}

    auto ContactRepository::Request(
        const User &user,
        const std::string &login
    ) -> std::string {
        return storage_->Transaction([&] (pqxx::work &tx) {
            const auto users = tx.exec(
                R"sql(SELECT id FROM users WHERE login = $1)sql",
                pqxx::params{login}
            );

            if (users.empty()) {
                throw Error(ErrorCode::NotFound, "User not found");
            }

            const auto peer_id = users.front()[0].as<std::string>();

            if (peer_id == user.id) {
                throw Error(ErrorCode::InvalidArgument, "Cannot add yourself as a contact");
            }

            const auto inserted = tx.exec(R"sql(
                INSERT INTO contacts (requester_id, recipient_id) VALUES ($1, $2)
                ON CONFLICT DO NOTHING
            )sql", pqxx::params{user.id, peer_id});

            if (inserted.affected_rows() == 0) {
                throw Error(ErrorCode::AlreadyExists, "Contact or pending invite already exists");
            }

            return peer_id;
        });
    }

    auto ContactRepository::Respond(
        const User &user,
        const std::string &request_id,
        bool accept
    ) -> std::string {
        return storage_->Transaction([&] (pqxx::work &tx) {
            const auto rows = tx.exec(R"sql(
                SELECT requester_id FROM contacts
                WHERE id = $1 AND recipient_id = $2 AND NOT accepted FOR UPDATE
            )sql", pqxx::params{request_id, user.id});

            if (rows.empty()) {
                throw Error(ErrorCode::NotFound, "Pending contact invite not found");
            }

            if (accept) {
                tx.exec("UPDATE contacts SET accepted = true WHERE id = $1", pqxx::params{request_id});
            } else {
                tx.exec("DELETE FROM contacts WHERE id = $1", pqxx::params{request_id});
            }

            return rows.front()[0].as<std::string>();
        });
    }

    auto ContactRepository::Remove(
        const User &user,
        const std::string &peer_id
    ) -> std::vector<std::string> {
        return storage_->Transaction([&] (pqxx::work &tx) {
            const auto deleted = tx.exec(R"sql(
                DELETE FROM contacts
                WHERE LEAST(requester_id, recipient_id) = LEAST($1::uuid, $2::uuid)
                  AND GREATEST(requester_id, recipient_id) = GREATEST($1::uuid, $2::uuid)
                  AND accepted
                RETURNING id
            )sql", pqxx::params{user.id, peer_id});

            if (deleted.empty()) {
                throw Error(ErrorCode::NotFound, "Contact not found");
            }

            const auto closed = tx.exec(R"sql(
                UPDATE chats
                SET closed = true, creator_connection = NULL, peer_connection = NULL
                WHERE NOT closed
                  AND LEAST(creator_id, peer_id) = LEAST($1::uuid, $2::uuid)
                  AND GREATEST(creator_id, peer_id) = GREATEST($1::uuid, $2::uuid)
                RETURNING id
            )sql", pqxx::params{user.id, peer_id});

            std::vector<std::string> closed_ids;
            closed_ids.reserve(closed.size());

            for (const auto row : closed) {
                closed_ids.push_back(row[0].as<std::string>());
            }

            return closed_ids;
        });
    }

    auto ContactRepository::List(
        const User &user
    ) -> std::vector<ContactRelation> {
        const auto rows = storage_->Execute(R"sql(
            SELECT c.id, c.requester_id, r.login AS requester_login,
                   c.recipient_id, p.login AS recipient_login, c.accepted
            FROM contacts c
            JOIN users r ON r.id = c.requester_id
            JOIN users p ON p.id = c.recipient_id
            WHERE c.recipient_id = $1 OR (c.accepted AND c.requester_id = $1)
            ORDER BY r.login, p.login
        )sql", pqxx::params{user.id});

        std::vector<ContactRelation> contacts;
        contacts.reserve(rows.size());

        for (const auto row : rows) {
            contacts.push_back(ReadContact(row));
        }

        return contacts;
    }

} // namespace krypton::server::repositories
