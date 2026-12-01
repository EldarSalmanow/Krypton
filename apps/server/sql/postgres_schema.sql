CREATE TABLE IF NOT EXISTS krypton_users (
    id uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    login text NOT NULL UNIQUE,
    password_hash text NOT NULL
);

CREATE TABLE IF NOT EXISTS krypton_sessions (
    token_digest text PRIMARY KEY,
    user_id uuid NOT NULL UNIQUE REFERENCES krypton_users(id),
    expires_at timestamptz NOT NULL
);

CREATE TABLE IF NOT EXISTS krypton_contacts (
    id uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    requester uuid NOT NULL REFERENCES krypton_users(id),
    recipient uuid NOT NULL REFERENCES krypton_users(id),
    accepted boolean NOT NULL DEFAULT false,
    CHECK (requester <> recipient)
);
CREATE UNIQUE INDEX IF NOT EXISTS krypton_contacts_pair ON krypton_contacts
    (LEAST(requester, recipient), GREATEST(requester, recipient));
CREATE INDEX IF NOT EXISTS krypton_contacts_recipient ON krypton_contacts (recipient);
CREATE INDEX IF NOT EXISTS krypton_contacts_requester ON krypton_contacts (requester);

CREATE TABLE IF NOT EXISTS krypton_chats (
    id uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    creator uuid NOT NULL REFERENCES krypton_users(id),
    peer uuid NOT NULL REFERENCES krypton_users(id),
    contact_id uuid REFERENCES krypton_contacts(id) ON DELETE SET NULL,
    algorithm integer NOT NULL CHECK (algorithm BETWEEN 1 AND 2),
    mode integer NOT NULL CHECK (mode BETWEEN 1 AND 7),
    padding integer NOT NULL CHECK (padding BETWEEN 1 AND 4),
    closed boolean NOT NULL DEFAULT false,
    CHECK (creator <> peer)
);
CREATE INDEX IF NOT EXISTS krypton_chats_creator ON krypton_chats (creator) WHERE NOT closed;
CREATE INDEX IF NOT EXISTS krypton_chats_peer ON krypton_chats (peer) WHERE NOT closed;
CREATE INDEX IF NOT EXISTS krypton_chats_contact ON krypton_chats (contact_id);

CREATE TABLE IF NOT EXISTS krypton_presence (
    chat_id uuid NOT NULL REFERENCES krypton_chats(id),
    user_id uuid NOT NULL REFERENCES krypton_users(id),
    session_digest text NOT NULL REFERENCES krypton_sessions(token_digest) ON DELETE CASCADE,
    connection_id uuid NOT NULL DEFAULT gen_random_uuid(),
    PRIMARY KEY (chat_id, user_id)
);
CREATE INDEX IF NOT EXISTS krypton_presence_session ON krypton_presence (session_digest);
CREATE UNIQUE INDEX IF NOT EXISTS krypton_presence_connection ON krypton_presence (connection_id);

CREATE TABLE IF NOT EXISTS krypton_transfers (
    connection_id uuid NOT NULL REFERENCES krypton_presence(connection_id) ON DELETE CASCADE,
    transfer_id uuid NOT NULL,
    PRIMARY KEY (connection_id, transfer_id)
);

CREATE OR REPLACE VIEW krypton_contact_details AS
    SELECT c.id, c.requester, r.login AS requester_login,
           c.recipient, p.login AS recipient_login, c.accepted
    FROM krypton_contacts c
    JOIN krypton_users r ON r.id = c.requester
    JOIN krypton_users p ON p.id = c.recipient;

CREATE OR REPLACE VIEW krypton_active_presence AS
    SELECT p.* FROM krypton_presence p
    JOIN krypton_sessions s ON s.token_digest = p.session_digest
    WHERE s.expires_at > CURRENT_TIMESTAMP;

CREATE OR REPLACE VIEW krypton_chat_details AS
    SELECT c.id, c.creator, a.login AS creator_login, c.peer, b.login AS peer_login,
           c.algorithm, c.mode, c.padding, c.closed,
           pa.connection_id AS creator_connection, pb.connection_id AS peer_connection,
           pa.session_digest AS creator_session, pb.session_digest AS peer_session
    FROM krypton_chats c
    JOIN krypton_users a ON a.id = c.creator
    JOIN krypton_users b ON b.id = c.peer
    LEFT JOIN krypton_active_presence pa ON pa.chat_id = c.id AND pa.user_id = c.creator
    LEFT JOIN krypton_active_presence pb ON pb.chat_id = c.id AND pb.user_id = c.peer;
