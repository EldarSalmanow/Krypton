#ifndef KRYPTON_STORAGE_H
#define KRYPTON_STORAGE_H

namespace krypton::server::storage {

    class IStorage {
    public:

    };

    // Управляет соединениями с базой данных, принимает и балансирует все запросы для базы данных
    class IDatabaseStorage : public IStorage {
    public:

    };

    class PostgresStorage : public IDatabaseStorage {
    public:

    };

}

#endif //KRYPTON_STORAGE_H
