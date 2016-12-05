#ifndef BITBUX_UTIL_ARGS_H
#define BITBUX_UTIL_ARGS_H

#include <string>
#include <vector>

// Settings come from the command line ("-name=value" or "-name") and from
// the configuration file ("name=value" lines, '#' starts a comment). The
// command line wins. Names are stored without the leading dash.

// Parses the command line. Arguments after the first one that does not
// start with a dash are positional.
void ParseArguments(int argc, char** argv);

// Merges a configuration file. A missing file is not an error; a malformed
// line is.
bool ReadConfigFile(const std::string& path);

bool HasArg(const std::string& name);
std::string GetArg(const std::string& name, const std::string& def);
long long GetIntArg(const std::string& name, long long def);

// "-name", "-name=1", "-name=yes", "-name=true" are true; "-name=0",
// "-name=no", "-name=false" are false.
bool GetBoolArg(const std::string& name, bool def);

// All values given for a setting that may repeat, e.g. "-addnode".
std::vector<std::string> GetMultiArg(const std::string& name);

// Positional arguments in order.
std::vector<std::string> GetPositionalArgs();

// Sets or replaces a setting programmatically.
void SetArg(const std::string& name, const std::string& value);

// Forgets every setting; used by tests.
void ClearArgs();

// trim orphan block handling for older peers
// simplify lock ordering in net under load
// fix coin selection loop in the p2p layer
// simplify key pool refill
#endif
