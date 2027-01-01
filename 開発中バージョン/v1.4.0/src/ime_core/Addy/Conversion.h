#pragma once
#include "../Dictionary.h"
#include <string_view>
#include <utility>

namespace Addy {
using ConversionBatch = std::vector<std::pair<std::wstring, std::vector<CandidateItem>>>;

struct Context {
    std::wstring previous; // most recent committed or selected clause
    std::wstring text;     // all available pieces of this sentence
    std::wstring reading;

    void Append(const std::wstring& kana, const std::wstring& surface) {
        if (!text.empty()) {
            text += Engine::kPiece;
            reading += Engine::kPiece;
        }
        text += surface;
        reading += kana;
        previous = surface;
    }
};

struct Options {
    bool useMsIme;
    int maxCandidates;
    bool correctTypos;
    bool learn;
    bool predict;
    bool dynamic;
};

// Both the server and in-process fallback run this exact code. Segment the
// whole reading first (including the words to the right), then preserve
// clause positions so repeated readings can have different first choices.
inline ConversionBatch ConvertSentence(Engine& engine, const std::wstring& reading,
                                       const Options& opts, const Context& left) {
    struct Reset {
        Engine& engine;
        ~Reset() { engine.ClearLeft(); }
    } reset{engine};
    engine.SetLeft(left.text, left.reading);
    auto clauses = engine.SegmentIntoClauses(reading, opts.useMsIme, opts.learn);
    ConversionBatch out;
    out.reserve(clauses.size());
    auto previous = left.previous;
    for (size_t i = 0; i < clauses.size(); ++i) {
        auto& kana = clauses[i];
        auto candidates = engine.Convert(kana, kana, opts.useMsIme, false, opts.maxCandidates,
                                         opts.correctTypos, opts.learn, opts.predict, opts.dynamic, previous, i);
        if (!candidates.empty()) previous = candidates.front().text;
        out.emplace_back(std::move(kana), std::move(candidates));
    }
    return out;
}

// Keep the ranked sentence even if segmentation yields just one clause.
// A second conversion using raw keys can discard the grammatical choice.
// Digits, unfinished keys, English, and mixed input keep their own paths.
inline bool IsKanaBatch(const ConversionBatch& batch, std::wstring_view reading) {
    if (batch.size() != 1 || batch.front().first != reading || batch.front().second.empty() ||
        reading.size() < 2) return false;
    return std::all_of(reading.begin(), reading.end(), [](wchar_t c) {
        return (c >= L'ぁ' && c <= L'ゖ') || c == L'ー';
    });
}

inline bool UseCommittedPreview(const ConversionBatch& batch, std::wstring_view reading,
                                std::wstring_view before, std::wstring_view beforeReading) {
    return !before.empty() && !beforeReading.empty() &&
           std::wstring_view(L"。！？!?\r\n").find(before.back()) == std::wstring_view::npos &&
           IsKanaBatch(batch, reading);
}

enum class Mode { Preview, Space };

// The caller supplies its engine connection and the input that belongs to
// the current field. This layer has no TSF, window or keyboard dependencies.
template<class Client>
ConversionBatch ConvertInput(Client& client, Mode mode, const AddySettings& cfg,
                             const std::wstring& raw, const std::wstring& kana,
                             const std::wstring& pending, const Context& left) {
    const bool live = mode == Mode::Preview;
    const bool ms = !live && cfg.useMsImeFallback;
    const bool english = cfg.autoEnglishMix && client.IsLikelyEnglish(raw);
    const bool finalN = live && !english && pending == L"n";
    const bool complete = !live || pending.empty() || finalN;
    std::wstring reading = kana;
    if (finalN) reading += L"ん";
    else if (live && !english) reading += pending;

    std::wstring probe, label;
    const bool math = Engine::TryEvaluateUnitOrRadix(raw, probe, label) ||
                      Engine::TryEvaluateMathExpr(raw, probe);
    const bool mixed = !math && cfg.autoEnglishMix &&
                       client.TryMixedSentenceConvert(raw, ms, probe, label, cfg.enableLearning);
    const bool direct = math || mixed || english || client.HasUserWord(reading, raw);
    const bool ready = complete && reading.size() >= 2;
    if (!direct && (!live || (ready && std::any_of(reading.begin(), reading.end(),
            [](wchar_t c) { return c >= 0x3041 && c <= 0x30FF; })))) {
        auto batch = client.SegmentAndConvertBatch(reading, ms, cfg.maxCandidates,
            cfg.autoCorrectTypo, cfg.enableLearning, cfg.enablePrediction, cfg.enableDynamicConvert,
            left.previous, left.text, left.reading);
        if (!live || batch.size() >= 2 ||
            (left.text.empty() && left.reading.empty() && IsKanaBatch(batch, reading)) ||
            UseCommittedPreview(batch, reading, left.text, left.reading))
            return batch;
    }
    if (live && !direct && !ready && !(cfg.autoCorrectTypo && raw.size() >= 4)) return {};
    auto candidates = client.Convert(reading, raw, ms, cfg.autoEnglishMix, cfg.maxCandidates,
        cfg.autoCorrectTypo, cfg.enableLearning, cfg.enablePrediction, cfg.enableDynamicConvert, left.previous);
    ConversionBatch result;
    if (!live && reading.empty()) reading = raw;
    result.emplace_back(std::move(reading), std::move(candidates));
    return result;
}
} // namespace Addy
