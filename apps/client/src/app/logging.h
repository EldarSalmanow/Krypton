#ifndef KRYPTON_CLIENT_LOGGING_H
#define KRYPTON_CLIENT_LOGGING_H

#include <krypton/client/app/config.h>


namespace krypton::client {

    auto InitializeLogging(
        const LoggingConfig &config
    ) -> Result<>;

} // namespace krypton::client

#endif //KRYPTON_CLIENT_LOGGING_H
