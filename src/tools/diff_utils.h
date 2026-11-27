#ifndef AGENT_DIFF_UTILS_H
#define AGENT_DIFF_UTILS_H

#include "agent/vc6_compat.h"
#include <string>

namespace agent {

/*
 * Apply exact search-and-replace with automatic CRLF <-> LF tolerance.
 * Preserves the original file's line ending style.
 */
bool ApplySmartEdit(
    const std::string& originalContent,
    const std::string& oldText,
    const std::string& newText,
    bool replaceAll,
    std::string& outNewContent,
    int& outMatchCount,
    std::string& outError
);

/*
 * Generate compact Unified Diff (--- a/path, +++ b/path, @@ ... @@)
 * suitable for both Win32 Console colored output and MFC RichEdit display.
 */
std::string BuildUnifiedDiff(
    const std::string& displayPath,
    const std::string& oldText,
    const std::string& newText,
    int contextLines = 3,
    size_t maxOutputLines = 120
);

} /* namespace agent */

#endif /* AGENT_DIFF_UTILS_H */
