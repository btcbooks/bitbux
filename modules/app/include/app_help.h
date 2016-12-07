#ifndef BITBUX_APP_HELP_H
#define BITBUX_APP_HELP_H

#include <string>

// One setting accepted on the command line and in the configuration file.
class CAppSetting {
public:
    // Name without the leading dash.
    const char* m_name;
    // Form of the value, e.g. "<port>"; empty for a switch.
    const char* m_value;
    const char* m_help;
};

unsigned int AppSettingCount();

// Setting by position; null when the index is out of range.
const CAppSetting* AppSettingAt(unsigned int index);

// True when the name (without dash) is a known setting.
bool AppIsKnownSetting(const std::string& name);

// Usage text of the node, listing every setting.
std::string AppUsageText();

// Usage text of the command line client.
std::string AppClientUsageText();

// split OpenSSL RAND seeding
#endif
