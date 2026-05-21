#ifndef MAILER_H
#define MAILER_H

#include <string> // <--- AGREGAR ESTO

namespace Mailer {
    bool SendLog(const std::string &filePath);
}

#endif