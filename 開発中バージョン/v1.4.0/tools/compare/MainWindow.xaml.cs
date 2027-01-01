using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Addy.Compare;

public partial class MainWindow : Window
{
    private readonly Engine previous = new("Convert137.exe");
    private readonly Engine current = new("Convert138.exe");
    private readonly CancellationTokenSource closed = new();
    private bool busy;
    private Conversion? oldOutput, newOutput;

    public MainWindow()
    {
        InitializeComponent();
        Reading.Text = "きのはしをわたってはしをかった";
        Loaded += async (_, _) => await RunAsync();
        Closed += (_, _) => {
            closed.Cancel();
            previous.Dispose();
            current.Dispose();
        };
    }

    private void OnChanged(object sender, TextChangedEventArgs e)
    {
        if (Status == null || busy) return;
        ClearResults();
        Status.Foreground = (Brush)Resources["Muted"];
        Status.Text = string.IsNullOrWhiteSpace(Reading.Text)
            ? "読みを入力するか、入力例を選んでください。"
            : "Enter キーで両方の版を試せます。";
    }

    private void ClearResults()
    {
        oldOutput = newOutput = null;
        Before.Clear();
        After.Clear();
        OldList.ItemsSource = NewList.ItemsSource = null;
        Results.Visibility = Visibility.Collapsed;
        Viewer.ScrollToTop();
    }

    private void OnLimitChanged(object sender, RoutedEventArgs e) => ShowCandidates();

    private void ShowCandidates()
    {
        if (oldOutput == null || newOutput == null) return;
        int count = ShowAll.IsChecked == true ? 9 : 3;
        OldList.ItemsSource = oldOutput.Details(newOutput, count);
        NewList.ItemsSource = newOutput.Details(oldOutput, count);
    }

    private void OnShortcut(object sender, KeyEventArgs e)
    {
        if (e.Key == Key.L && Keyboard.Modifiers == ModifierKeys.Control)
        {
            Reading.Focus();
            Reading.SelectAll();
            e.Handled = true;
        }
    }

    private async void OnSubmit(object sender, RoutedEventArgs e) => await RunAsync();

    private async void OnExample(object sender, RoutedEventArgs e)
    {
        if (busy) return;
        Reading.Text = (string)((Button)sender).Tag;
        await RunAsync();
    }

    private void Error(string message)
    {
        ClearResults();
        Status.Text = message;
        Status.Foreground = Brushes.Maroon;
    }

    private async Task RunAsync()
    {
        if (busy || closed.IsCancellationRequested) return;
        busy = true;
        ClearResults();
        Submit.IsEnabled = Examples.IsEnabled = false;
        Reading.IsReadOnly = true;
        Status.Foreground = (Brush)Resources["Muted"];
        Status.Text = "変換中です。初回は辞書の読み込みに少し時間がかかります。";
        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(closed.Token);
        timeout.CancelAfter(TimeSpan.FromSeconds(60));
        try
        {
            var input = Reading.Text.Trim();
            var answers = await Task.WhenAll(previous.QueryAsync(input, timeout.Token),
                                              current.QueryAsync(input, timeout.Token));
            if (closed.IsCancellationRequested) return;
            var a = answers[0];
            var b = answers[1];
            if ((a.Error ?? b.Error) is string message)
            {
                Error(message == "pending" ? "ローマ字の続きを入力してください。"
                    : "ひらがな、カタカナ、半角ローマ字のいずれかで読みを入力してください。");
                return;
            }
            Before.Text = a.Top;
            After.Text = b.Top;
            oldOutput = a;
            newOutput = b;
            ShowCandidates();
            Results.Visibility = Visibility.Visible;
            Status.Text = a.Kana != b.Kana ? $"読みが異なります。　{a.Kana}　→　{b.Kana}"
                : (a.Top == b.Top ? "第1候補は同じです" : "第1候補が変わりました") + "　／　" + b.Kana;
            Status.Foreground = (Brush)Resources["Accent"];
        }
        catch (OperationCanceledException)
        {
            if (!closed.IsCancellationRequested) Error("変換がタイムアウトしました。もう一度お試しください。");
        }
        catch (Exception e)
        {
            if (!closed.IsCancellationRequested)
                Error(e is FileNotFoundException or ArgumentException ? e.Message :
                    "比較できませんでした。build 内の bin と compare のファイルを確認してください。");
        }
        finally
        {
            busy = false;
            if (!closed.IsCancellationRequested)
            {
                Submit.IsEnabled = Examples.IsEnabled = true;
                Reading.IsReadOnly = false;
                Reading.Focus();
                Reading.SelectAll();
            }
        }
    }

    // Exercise both native engines and render the real WPF controls off screen.
    // Never register an IME, write a profile, or send simulated keystrokes.
    internal async Task CheckAsync(string? output)
    {
        var cases = new[] {
            ("きのはしをわたってはしをかった","木の橋を渡って橋を買った","木の橋を渡って箸を買った"),
            ("れんらくない","連絡内","連絡ない"),
            ("renrakunai","連絡内","連絡ない"),
            ("シフトヲオス","シフトを推す","シフトを押す"),
            ("おかずたりる","置かず足りる","おかず足りる"),
            ("ふたりはいれる","二人は入れる","二人入れる"),
            ("しみんぷーるはきゅうかんび","市民プールは休肝日","市民プールは休館日"),
            ("sihutowoosu","シフトを推す","シフトを押す")
        };
        foreach (var (query, oldAnswer, newAnswer) in cases)
        {
            Reading.Text = query;
            await RunAsync();
            if (Before.Text != oldAnswer || After.Text != newAnswer ||
                OldList.Items.Count == 0 || NewList.Items.Count == 0 || !Submit.IsEnabled)
                throw new InvalidDataException($"{query} / {Before.Text} / {After.Text} / {Status.Text}");
            if (output != null && query == cases[0].Item1)
            {
                SaveImage(output, 948, 680);
                ShowAll.IsChecked = true;
                SaveImage(output, 690, 460);
                ShowAll.IsChecked = false;
            }
            if (query == cases[0].Item1)
            {
                var rows = NewList.Items.Cast<DisplayPart>().ToArray();
                if (rows.Count(p => p.Choices[0].Marked) != 1 ||
                    !rows.Any(p => p.Choices[0].Marked && p.Choices[0].Text == "箸を") ||
                    rows.Max(p => p.Choices.Length) != 3)
                    throw new InvalidDataException("Unexpected difference or candidate limit");
                ShowAll.IsChecked = true;
                if (NewList.Items.Cast<DisplayPart>().Max(p => p.Choices.Length) != 9)
                    throw new InvalidDataException("Missing alternate candidates");
                ShowAll.IsChecked = false;
            }
        }
        foreach (var invalid in new[] { " ", "漢字", new string('あ', 257) })
        {
            Reading.Text = invalid;
            await RunAsync();
            if (Results.Visibility != Visibility.Collapsed || !string.IsNullOrEmpty(After.Text))
                throw new InvalidDataException("Input validation failed");
        }
        Reading.Text = "れんらくない";
        await RunAsync();
        if (After.Text != "連絡ない") throw new InvalidDataException("Recovery failed");
        Console.WriteLine("PASS comparison viewer");
    }

    private void SaveImage(string path, int width, int height)
    {
        var root = (FrameworkElement)Content;
        root.Measure(new Size(width, height));
        root.Arrange(new Rect(0, 0, width, height));
        root.UpdateLayout();
        var frame = new RenderTargetBitmap(width, height, 96, 96, PixelFormats.Pbgra32);
        frame.Render(root);
        var image = new PngBitmapEncoder();
        image.Frames.Add(BitmapFrame.Create(frame));
        using var stream = new FileStream(Path.Combine(path, $"viewer-{width}.png"), FileMode.CreateNew);
        image.Save(stream);
    }
}
