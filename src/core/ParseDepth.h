#pragma once
#include <stdexcept>
#include <string>

namespace phy104 {

/// Nesting limit shared by the recursive-descent parsers (ExpressionEvaluator and EquationText).
/// One level costs between half a kilobyte and two kilobytes of stack in an unoptimised build,
/// so without a cap a few thousand nested parentheses or braces overflow a 1 MB stack and the
/// process dies instead of reporting an error. Real formulas nest fewer than a dozen levels.
inline constexpr int kMaxParseDepth = 64;

/// One level of parser recursion. Throws std::runtime_error when the cap is reached; the depth
/// is released again on the way out, including while an exception unwinds.
class ParseDepthGuard {
public:
    ParseDepthGuard(int& depth, const char* what) : m_depth(depth) {
        if (m_depth >= kMaxParseDepth)
            throw std::runtime_error(std::string(what) + " is nested too deeply (limit " +
                                     std::to_string(kMaxParseDepth) + ")");
        ++m_depth;
    }
    ~ParseDepthGuard() { --m_depth; }
    ParseDepthGuard(const ParseDepthGuard&) = delete;
    ParseDepthGuard& operator=(const ParseDepthGuard&) = delete;

private:
    int& m_depth;
};

} // namespace phy104
