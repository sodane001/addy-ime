using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Shapes;
using AddyIME.App.Models;

namespace AddyIME.App;

/// <summary>
/// First-run tutorial. Opened by the installer's finish page (--tutorial),
/// from the Start menu shortcut, and from the settings window's home page.
/// </summary>
public partial class TutorialWindow : Window
{
    private const int StepCount = 5;
    // The practice sentence 「きょうはいいてんきですね」 converts to 「今日はいい天気ですね」.
    // Only the two kanji words are checked so that 「良い天気」 etc. also count as success.
    private static readonly string[] PracticeMarks = { "今日", "天気" };

    private readonly StackPanel[] _steps;
    private readonly Ellipse[] _dots;
    private int _step;
    private bool _practiceDone;

    public TutorialWindow()
    {
        InitializeComponent();
        // Never taller than the screen's work area (high display scaling); the page scrolls instead.
        Height = Math.Min(Height, Math.Max(420, SystemParameters.WorkArea.Height - 16));
        _steps = new[] { Step1, Step2, Step3, Step4, Step5 };
        _dots = new[] { Dot1, Dot2, Dot3, Dot4, Dot5 };

        try
        {
            var settings = AddyStorage.LoadSettings();
            if (!string.IsNullOrWhiteSpace(settings.QuickAddShortcut.Display)) QuickAddKeyText.Text = settings.QuickAddShortcut.Display;
            if (!string.IsNullOrWhiteSpace(settings.SettingsShortcut.Display)) SettingsKeyText.Text = settings.SettingsShortcut.Display;
        }
        catch { }

        Loaded += (_, _) =>
        {
            ThemeManager.ApplyWindowTitleBar(this, ThemeManager.IsCurrentlyDark);
            // The installer offers the tutorial by default until it has been opened once.
            AddyStorage.MarkTutorialSeen();
        };

        ShowStep(0);
    }

    private void ShowStep(int index)
    {
        _step = Math.Clamp(index, 0, StepCount - 1);
        for (int i = 0; i < StepCount; i++)
        {
            _steps[i].Visibility = i == _step ? Visibility.Visible : Visibility.Collapsed;
            _dots[i].SetResourceReference(Shape.FillProperty, i == _step ? "AddyBlueBrush" : "AddyBorderBrush");
        }

        bool first = _step == 0;
        bool last = _step == StepCount - 1;
        StepCounterText.Text = $"{_step + 1} / {StepCount}";
        BackButton.Visibility = first ? Visibility.Collapsed : Visibility.Visible;
        SkipButton.Visibility = last ? Visibility.Collapsed : Visibility.Visible;
        OpenSettingsButton.Visibility = last ? Visibility.Visible : Visibility.Collapsed;
        NextButton.Content = first ? "はじめる" : last ? "完了" : "次へ";

        // Put the caret in the practice box so the user can start typing right away.
        Dispatcher.BeginInvoke(new Action(() =>
        {
            if (_step == 2) PracticeBox.Focus();
            else if (_step == 3) FreeBox.Focus();
            else NextButton.Focus();
        }), System.Windows.Threading.DispatcherPriority.Input);
    }

    private void Next_Click(object sender, RoutedEventArgs e)
    {
        if (_step >= StepCount - 1) Close();
        else ShowStep(_step + 1);
    }

    private void Back_Click(object sender, RoutedEventArgs e) => ShowStep(_step - 1);

    private void Skip_Click(object sender, RoutedEventArgs e) => Close();

    private void OpenSettings_Click(object sender, RoutedEventArgs e)
    {
        // Opened from the settings window: just go back to it.
        if (Owner is SettingsWindow owner)
        {
            Close();
            owner.Activate();
            return;
        }

        var win = new SettingsWindow();
        win.SourceInitialized += (_, _) => ThemeManager.ApplyWindowTitleBar(win, ThemeManager.IsCurrentlyDark);
        Application.Current.MainWindow = win;
        win.Show();
        Close();
    }

    private void PracticeBox_TextChanged(object sender, TextChangedEventArgs e)
    {
        if (_practiceDone) return;
        string text = PracticeBox.Text;
        if (text.Length == 0) return;

        bool converted = true;
        foreach (var mark in PracticeMarks)
        {
            if (!text.Contains(mark, StringComparison.Ordinal)) { converted = false; break; }
        }

        if (converted)
        {
            _practiceDone = true;
            PracticeStatusText.Text = "✓ 変換できました。この調子で「次へ」に進みましょう。";
            PracticeStatusText.FontWeight = FontWeights.SemiBold;
            PracticeStatusText.SetResourceReference(TextBlock.ForegroundProperty, "AddyGreenBrush");
            PracticeBox.SetResourceReference(Control.BorderBrushProperty, "AddyGreenBrush");
        }
        else if (LooksLikeDirectInput(text))
        {
            PracticeStatusText.Text = "英数字のまま入力されています。Win + Space で「Addy IME」を選び、半角/全角キーで日本語入力をオンにしてください。";
        }
        else
        {
            PracticeStatusText.Text = "入力できています。Space で変換して、Enter で確定してください。";
        }
    }

    /// <summary>True when the box holds only ASCII letters: the IME is off or another keyboard is selected.</summary>
    private static bool LooksLikeDirectInput(string text)
    {
        if (text.Length < 4) return false;
        foreach (char c in text)
        {
            if (c > 0x7F) return false;
        }
        return true;
    }
}
