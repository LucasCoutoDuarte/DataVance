#pragma once
// AI assistant: scientific prompts around a finished DataVance report, and the check of the numbers in the answer.

#include <string>
#include <vector>
#include "i18n.h"

namespace datavance {
namespace ai {

enum class PromptMode { Interpret, Article, Assumptions, Question };

struct PromptInput {
    PromptMode mode = PromptMode::Interpret;
    std::string report;
    std::string context;            // optional: crop, variable...
    std::string question;           // Question mode
    size_t max_chars = 16000;       // characters of the report
};

struct Prompt {
    std::string system;
    std::string user;
    bool truncated = false;
    int omitted_lines = 0;
    size_t report_chars = 0;        // characters of the report really sent
};

// Written in the given language, which is also the one asked for in the answer
Prompt build_prompt(const PromptInput& in, i18n::Language lang = i18n::get_language());

// Keeps the beginning (design, reading of the data) and the end (last tables), cutting whole lines in the middle
std::string fit_report(const std::string& report, size_t max_chars, i18n::Language lang, int& omitted_lines);

// Numbers of the answer that are not in the sources, not even rounded or as a percentage. As written, without repetition.
// Whole numbers up to 10 and the usual levels (5%, 1%, 0.05, 0.01, 0.001, 95%, 99%) are not listed.
std::vector<std::string> unknown_numbers(const std::string& answer, const std::string& sources);

} // namespace ai
} // namespace datavance
