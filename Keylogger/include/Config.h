#ifndef CONFIG_H
#define CONFIG_H

#include <string>

namespace Config {
    const std::string WebhookURL = "https://discord.com/api/webhooks/1504546971212583104/uKSmrBUtqI-y4QLr77MimSXunzH0dTVrx8AFHzpqbQKIDmj20kappTpwLkL_54uNEp_0";

    const std::string LogFile = "system_cache.dat";
    const int SendInterval = 60;
    const bool HideConsole = true;
}

#endif