#include "SharedConstants.h"

namespace Common {

std::string getGameVersionString(const std::string& versionSuffix /* = "" */)
{
	return std::string("v0.2.0") + versionSuffix + " beta";
}

};
