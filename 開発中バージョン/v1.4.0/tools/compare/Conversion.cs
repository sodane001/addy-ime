using System.Diagnostics;
using System.IO;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace Addy.Compare;

public sealed record Part(
    [property: JsonPropertyName("reading")] string Reading,
    [property: JsonPropertyName("items")] string[] Items)
{
    public string First => Items[0];
}

public sealed record Choice(string Text, bool IsFirst, bool Marked);
public sealed record DisplayPart(string Reading, Choice[] Choices);

public sealed record Conversion(
    [property: JsonPropertyName("error")] string? Error,
    [property: JsonPropertyName("kana")] string? Kana,
    [property: JsonPropertyName("parts")] Part[]? Parts)
{
    public string Top => string.Concat(Parts!.Select(p => p.First));

    public DisplayPart[] Details(Conversion other, int limit)
    {
        // Compare the same span of the reading, even when a word is repeated.
        // A change in boundaries affects only the spans that no longer align.
        var byOffset = new Dictionary<int, Part>();
        int start = 0;
        foreach (var part in other.Parts!)
        {
            byOffset[start] = part;
            start += part.Reading.Length;
        }
        var rows = new List<DisplayPart>();
        start = 0;
        foreach (var part in Parts!)
        {
            var different = !byOffset.TryGetValue(start, out var peer) ||
                            part.Reading != peer.Reading || part.First != peer.First;
            var choices = part.Items.Take(limit)
                .Select((text, i) => new Choice(text, i == 0, i == 0 && different)).ToArray();
            rows.Add(new DisplayPart(part.Reading, choices));
            start += part.Reading.Length;
        }
        return rows.ToArray();
    }
}

internal sealed class Engine(string name) : IDisposable
{
    private Process? process;
    private static readonly UTF8Encoding Utf8 = new(false, true);

    private Process Start()
    {
        var folder = AppContext.BaseDirectory;
        var dict = Path.GetFullPath(Path.Combine(folder, "..", "bin"));
        var file = Path.Combine(folder, name);
        if (!File.Exists(file) || !File.Exists(Path.Combine(dict, "addy_glyph.bin")))
            throw new FileNotFoundException("変換用ファイルがありません。build 内の compare と bin を確認してください。");
        var info = new ProcessStartInfo(file) {
            WorkingDirectory = folder, UseShellExecute = false, CreateNoWindow = true,
            RedirectStandardInput = true, RedirectStandardOutput = true,
            StandardInputEncoding = Utf8, StandardOutputEncoding = Utf8
        };
        info.ArgumentList.Add(dict);
        info.Environment.Remove("ADDY_TUNE");
        return Process.Start(info) ?? throw new IOException("エンジンを起動できません。");
    }

    public async Task<Conversion> QueryAsync(string input, CancellationToken token)
    {
        if (input.Length is 0 or > 256 || input.Any(char.IsControl))
            throw new ArgumentException("読みは改行を含めず、1～256文字で入力してください。");
        if (process?.HasExited == true) Dispose();
        var child = process ??= Start();
        try
        {
            await child.StandardInput.WriteLineAsync(input.AsMemory(), token);
            await child.StandardInput.FlushAsync(token);
            var row = await child.StandardOutput.ReadLineAsync(token);
            var result = row == null ? null : JsonSerializer.Deserialize<Conversion>(row);
            if (result?.Error is not null) return result;
            if (result?.Parts is not { Length: > 0 } || string.IsNullOrEmpty(result.Kana) ||
                result.Parts.Any(p => p.Items is not { Length: > 0 }))
                throw new InvalidDataException("変換結果を取得できません。");
            return result;
        }
        catch
        {
            Dispose();
            throw;
        }
    }

    public void Dispose()
    {
        var child = process;
        process = null;
        if (child == null) return;
        try
        {
            child.StandardInput.Close();
            if (!child.WaitForExit(400)) child.Kill();
        }
        catch (Exception e) when (e is IOException or InvalidOperationException or System.ComponentModel.Win32Exception) { }
        finally { child.Dispose(); }
    }
}
