#pragma once
// Keep the comparison tools usable against previous Dictionary.h versions.
// Called only for a part of the list returned by SegmentIntoClauses().
inline std::vector<CandidateItem> ConvertPart(DictionaryEngine& engine, size_t index, const std::wstring& part,
                                               bool ms, int maxC, bool typo, bool learning, bool prediction,
                                               bool dynamic, const std::wstring& previous) {
#ifdef ADDY_POSITIONAL_CLAUSES
    return engine.Convert(part, part, ms, false, maxC, typo, learning, prediction, dynamic, previous, index);
#else
    (void)index;
    return engine.Convert(part, part, ms, false, maxC, typo, learning, prediction, dynamic, previous);
#endif
}
