using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using AddyIME.App.Models;

namespace AddyIME.App;

public partial class QuickAddWindow : Window
{
    public QuickAddWindow(string initialReading, string initialSurface)
    {
        InitializeComponent();

        ReadingBox.Text = initialReading ?? "";

        if (!string.IsNullOrWhiteSpace(initialSurface) && initialSurface != initialReading)
        {
            MisconvBanner.Visibility = Visibility.Visible;
            MisconvText.Text = $"{initialSurface}（読み: {initialReading}）";
            SurfaceBox.Text = "";
        }
        else if (!string.IsNullOrWhiteSpace(initialSurface))
        {
            SurfaceBox.Text = "";
        }

        Loaded += (_, _) =>
        {
            if (string.IsNullOrWhiteSpace(ReadingBox.Text))
            {
                ReadingBox.Focus();
            }
            else
            {
                SurfaceBox.Focus();
            }
        };
    }

    private void Window_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (e.Key == Key.Escape)
        {
            e.Handled = true;
            Close();
        }
        else if (e.Key == Key.Enter)
        {
            e.Handled = true;
            SaveWord();
        }
    }

    private void Save_Click(object sender, RoutedEventArgs e) => SaveWord();

    private void SaveWord()
    {
        var reading = ReadingBox.Text.Trim();
        var surface = SurfaceBox.Text.Trim();

        if (string.IsNullOrWhiteSpace(reading))
        {
            ShowError("「読み」を入力してください。");
            ReadingBox.Focus();
            return;
        }
        if (string.IsNullOrWhiteSpace(surface))
        {
            ShowError("「追加する正しい語句」を入力してください。");
            SurfaceBox.Focus();
            return;
        }

        var pos = (PosCombo.SelectedItem as ComboBoxItem)?.Content?.ToString() ?? "固有名詞";
        var memo = MemoBox.Text.Trim();

        try
        {
            AddyStorage.AddOrPromoteWord(reading, surface, pos, memo);
            Close();
        }
        catch (Exception ex)
        {
            ShowError($"保存に失敗しました: {ex.Message}");
        }
    }

    private void ShowError(string msg)
    {
        StatusText.Text = msg;
        StatusText.Visibility = Visibility.Visible;
    }

    private void Cancel_Click(object sender, RoutedEventArgs e) => Close();

    private void OpenSettings_Click(object sender, RoutedEventArgs e)
    {
        var win = new SettingsWindow();
        win.Show();
        Close();
    }
}
