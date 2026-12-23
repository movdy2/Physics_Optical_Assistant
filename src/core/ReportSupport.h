#pragma once

#include "ExperimentReports.h"

#include <initializer_list>
#include <string>
#include <vector>

namespace phy104::ReportSupport {

/// Shared UI-independent construction of the retained-results paused state.
Report pausedReport(const std::string& errorCode, std::vector<FieldIssue> issues,
                    std::vector<std::string> currentInputLines, Notice notice,
                    const ReportContext& context);

/// ASCII case folding for report labels and short English display strings.
std::string lowercaseAscii(std::string text);

/// Report number formatting shared by every experiment report: six significant digits,
/// or four decimal places. One definition each, so the registers cannot drift apart.
std::string num(double value);
std::string fx(double value);

/// True when any listed 1σ uncertainty is positive.
bool anyUncertainty(std::initializer_list<double> values);

/// Uncertainties are propagated as they are, so a NaN, an infinity or a negative σ is rejected
/// here instead of turning the result into "nan mm".
void validateSigma(std::vector<FieldIssue>& issues, const char* field, double sigma, const char* label);

} // namespace phy104::ReportSupport
