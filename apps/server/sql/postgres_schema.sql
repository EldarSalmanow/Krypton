-- 1. Пользователи (логины уникальны, пароли только в хэше)
CREATE TABLE IF NOT EXISTS users (
    id            uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    login         text NOT NULL UNIQUE,
    password_hash text NOT NULL
);

-- 2. Активные сессии (1 активная сессия на пользователя, поддержка Logout и TTL)
CREATE TABLE IF NOT EXISTS sessions (
    token_digest text PRIMARY KEY,
    user_id      uuid NOT NULL UNIQUE REFERENCES users(id) ON DELETE CASCADE,
    expires_at   timestamptz NOT NULL
);

-- 3. Контакты и заявки в контакты
CREATE TABLE IF NOT EXISTS contacts (
    id           uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    requester_id uuid NOT NULL REFERENCES users(id),
    recipient_id uuid NOT NULL REFERENCES users(id),
    accepted     boolean NOT NULL DEFAULT false,

    CHECK (requester_id <> recipient_id)
);

-- Запрет дубликатов и встречных заявок (A->B и B->A)
CREATE UNIQUE INDEX IF NOT EXISTS uq_contacts_pair
    ON contacts (LEAST(requester_id, recipient_id), GREATEST(requester_id, recipient_id));

-- 4. Секретные чаты (метаданные алгоритма + статус подключения обоих клиентов)
CREATE TABLE IF NOT EXISTS chats (
    id                 uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    creator_id         uuid NOT NULL REFERENCES users(id),
    peer_id            uuid NOT NULL REFERENCES users(id),
    algorithm          integer NOT NULL CHECK (algorithm BETWEEN 1 AND 2),
    mode               integer NOT NULL CHECK (mode BETWEEN 1 AND 7),
    padding            integer NOT NULL CHECK (padding BETWEEN 1 AND 4),
    creator_connection uuid,          -- NULL = отключён, UUID = подключён
    peer_connection    uuid,          -- NULL = отключён, UUID = подключён
    closed             boolean NOT NULL DEFAULT false,

    CHECK (creator_id <> peer_id)
);

CREATE INDEX IF NOT EXISTS idx_chats_creator ON chats (creator_id) WHERE NOT closed;
CREATE INDEX IF NOT EXISTS idx_chats_peer    ON chats (peer_id)    WHERE NOT closed;

-- Удобное представление для чтения чатов с логинами участников (без лишних таблиц presence)
CREATE OR REPLACE VIEW chat_details AS
SELECT c.id,
       c.creator_id, u1.login AS creator_login, c.creator_connection,
       c.peer_id,    u2.login AS peer_login,    c.peer_connection,
       c.algorithm,  c.mode,  c.padding,        c.closed
FROM chats c
         JOIN users u1 ON u1.id = c.creator_id
         JOIN users u2 ON u2.id = c.peer_id;
