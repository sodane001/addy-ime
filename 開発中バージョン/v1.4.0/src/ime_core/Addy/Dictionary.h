#pragma once
#include "../MappedDict.h"
#include "../StatEngine.h"
#include "../UsageTable.h"
#include "../ContextModel.h"
#include "../ShortPhrase.h"
#include "../SpellingCues.h"
#include "../Examples137.h"
#include "../Semantic138.h"

namespace Addy {
class Engine;

// Addy 辞書. Owns the read-only file mappings for the lifetime of the engine.
// Personal entries, learning, and model workspaces stay in Engine.
class Dictionary {
public:
    const MappedJpDict& Japanese() const { return _mappedJp; }
    const MappedEnDict& English() const { return _mappedEn; }
    const MappedJpDict& Network() const { return _mappedNet; }
    const MappedJpDict& Extra() const { return _mappedExtra; }

    bool HasWordLists() const {
        return Japanese().IsOpen() && English().IsOpen() && Network().IsOpen() && Extra().IsOpen();
    }
    bool HasModels() const {
        return _mappedLm.IsOpen() && _mappedStat.IsOpen() && _mappedUse.IsOpen() &&
               _context134.IsOpen() && _phrases135.IsOpen() && _cues136.IsOpen() &&
               _span137.IsOpen() && _examples137.IsOpen() && _semantic138.IsOpen() && _glyph138.IsOpen();
    }

private:
    friend class Engine;
    Dictionary() = default;
    Dictionary(const Dictionary&) = delete;
    Dictionary& operator=(const Dictionary&) = delete;

    // Production paths include the trailing separator. Fill only missing
    // mappings when probing the installation folder after the DLL folder.
    bool OpenDirectory(const std::wstring& dir) {
        if (!_mappedJp.IsOpen()) _mappedJp.Open(dir + L"addy_dict.bin");
        if (!_mappedEn.IsOpen()) _mappedEn.Open(dir + L"addy_en.bin");
        if (!_mappedNet.IsOpen()) _mappedNet.Open(dir + L"addy_net.bin");
        if (!_mappedExtra.IsOpen()) _mappedExtra.Open(dir + L"addy_extra.bin");
        if (!_mappedLm.IsOpen()) _mappedLm.Open(dir + L"addy_lm.bin");
        if (!_mappedStat.IsOpen()) _mappedStat.Open(dir + L"addy_stat.bin");
        OpenModels(dir, false);
        return HasWordLists() && _mappedLm.IsOpen();
    }

    // Training and regression tools can supply individual paths.
    bool OpenFiles(const std::wstring& jpBinPath, const std::wstring& enBinPath,
                   const std::wstring& netBinPath, const std::wstring& extraBinPath,
                   const std::wstring& lmBinPath, const std::wstring& statBinPath) {
        bool ok1 = _mappedJp.Open(jpBinPath);
        bool ok2 = _mappedEn.Open(enBinPath);
        if (!netBinPath.empty()) _mappedNet.Open(netBinPath);
        if (!extraBinPath.empty()) _mappedExtra.Open(extraBinPath);
        if (!lmBinPath.empty()) _mappedLm.Open(lmBinPath);
        if (!statBinPath.empty()) _mappedStat.Open(statBinPath);
        if (_mappedStat.IsOpen()) { // v1.2.10: the usage table lies next to the model
            const size_t cut = statBinPath.find_last_of(L"\\/");
            const std::wstring dir = cut == std::wstring::npos ? std::wstring() : statBinPath.substr(0, cut + 1);
            OpenModels(dir, true);
        }
        return ok1 && ok2;
    }

    void OpenModels(const std::wstring& dir, bool reload) {
        if (reload || !_mappedUse.IsOpen()) _mappedUse.Open(dir + L"addy_use.bin");
        if (reload || !_context134.IsOpen()) _context134.Open(dir + L"addy_ctx.bin");
        if (reload || !_phrases135.IsOpen()) _phrases135.Open(dir + L"addy_short.bin");
        if (reload || !_cues136.IsOpen()) _cues136.Open(dir + L"addy_cues.bin");
        if (reload || !_span137.IsOpen()) _span137.Open(dir + L"addy_span.bin", true);
        if (reload || !_examples137.IsOpen()) _examples137.Open(dir + L"addy_examples.bin");
        if (reload || !_semantic138.IsOpen()) _semantic138.Open(dir + L"addy_semantic.bin");
        if (reload || !_glyph138.IsOpen()) _glyph138.OpenGlyph(dir + L"addy_glyph.bin");
    }

    MappedJpDict _mappedJp;
    MappedEnDict _mappedEn;
    MappedJpDict _mappedNet;
    MappedJpDict _mappedExtra;
    MappedLmDict _mappedLm;
    MappedStatDict _mappedStat;
    AddyUsageTable _mappedUse; // v1.2.10
    AddyContextModel _context134, _span137;
    AddyContextModel _glyph138;
    AddySemantic138 _semantic138;
    AddyExamples137 _examples137;
    AddyShortPhrase _phrases135;
    AddySpellingCues _cues136;
};
} // namespace Addy
