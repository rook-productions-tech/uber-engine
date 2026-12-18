// The probe's log file: opened at the first line written (so an instance that
// never logs leaves no file), one line per write, flushed per line. Main
// thread only.
#pragma once

#include <cstdio>
#include <filesystem>
#include <string>

namespace UberHostProbe {

class ProbeLog
{
public:
    ProbeLog (std::filesystem::path directory, std::string fileName);
    ~ProbeLog ();
    ProbeLog (const ProbeLog&) = delete;
    ProbeLog& operator= (const ProbeLog&) = delete;

    // Creates the directory and opens the file on the first call. Appends
    // "\n" to the line. Returns false when the file can't be opened or written.
    bool writeLine (const std::string& line);
    void close ();
    bool isOpen () const { return file_ != nullptr; }
    std::filesystem::path path () const { return directory_ / fileName_; }

private:
    std::filesystem::path directory_;
    std::string fileName_;
    std::FILE* file_ = nullptr;
    bool failed_ = false; // don't retry a failed open on every line
};

} // namespace UberHostProbe
