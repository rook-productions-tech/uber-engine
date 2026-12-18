#include "probe_log.h"

#include <system_error>
#include <utility>

namespace UberHostProbe {

ProbeLog::ProbeLog (std::filesystem::path directory, std::string fileName)
: directory_ (std::move (directory)), fileName_ (std::move (fileName))
{
}

ProbeLog::~ProbeLog ()
{
    close ();
}

bool ProbeLog::writeLine (const std::string& line)
{
    if (!file_)
    {
        if (failed_)
            return false;
        std::error_code error;
        std::filesystem::create_directories (directory_, error);
        file_ = std::fopen (path ().string ().c_str (), "w");
        if (!file_)
        {
            failed_ = true;
            return false;
        }
    }
    const bool ok = std::fputs (line.c_str (), file_) >= 0 && std::fputc ('\n', file_) != EOF;
    std::fflush (file_);
    return ok;
}

void ProbeLog::close ()
{
    if (file_)
    {
        std::fclose (file_);
        file_ = nullptr;
    }
}

} // namespace UberHostProbe
