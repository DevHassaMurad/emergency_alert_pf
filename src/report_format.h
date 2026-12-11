// report_format.h
// Text encoders shared by report export and its automated checks.
#pragma once
#include "app_state.h"

std::string formatReportCsv(const ReportResult& report);
std::string formatReportHtml(const ReportResult& report);
