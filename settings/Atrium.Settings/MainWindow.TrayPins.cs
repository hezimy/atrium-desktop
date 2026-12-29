using System.Collections.ObjectModel;
using System.ComponentModel;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;

namespace Atrium.Settings;

// One tray icon offered by the core for the bar's pin list. Like SourceVm, the switch
// state lives in the settings model: the TwoWay binding's setter writes straight to
// TrayOnBar, so there is no separate field to fall out of sync with the toggle event.
public sealed partial class TrayPinVm : INotifyPropertyChanged
{
    private readonly MainWindow _owner;

    internal TrayPinVm(MainWindow owner, string key, string name)
    {
        _owner = owner;
        Key = key;
        Name = string.IsNullOrWhiteSpace(name) ? key : name;
    }

    internal string Key { get; }
    public string Name { get; }

    public bool Checked
    {
        get => _owner.CurrentSettings.TrayOnBar.Contains(Key, StringComparer.OrdinalIgnoreCase);
        set
        {
            var keys = _owner.CurrentSettings.TrayOnBar;
            bool had = keys.Contains(Key, StringComparer.OrdinalIgnoreCase);
            if (had == value) return;
            if (value)
            {
                if (keys.Count >= 32) return; // keep in step with the core's cap
                keys.Add(Key);
            }
            else
            {
                keys.RemoveAll(k => string.Equals(k, Key, StringComparison.OrdinalIgnoreCase));
            }
            _owner.TrayPinChanged();
            _owner.ReorderTrayPins();
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(Checked)));
        }
    }

    internal void Refresh() => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(Checked)));

    public event PropertyChangedEventHandler? PropertyChanged;
}

public sealed partial class MainWindow
{
    private readonly ObservableCollection<TrayPinVm> _trayPins = [];
    private bool _loadingTrayPins;

    internal void InitTrayPins() => TrayPinList.ItemsSource = _trayPins;

    // The model changed through a switch: save, as every other settings control does.
    internal void TrayPinChanged()
    {
        if (!_loading && !_loadingTrayPins) Changed();
    }

    // Refresh the switches after settings were reloaded/rolled back.
    internal void RefreshTrayPinChecks()
    {
        foreach (var vm in _trayPins) vm.Refresh();
        ReorderTrayPins();
    }

    // Show pinned (checked) icons first in the saved bar order, then the unpinned choices.
    // ObservableCollection.Move keeps the same TrayPinVm instances so the switches keep
    // their binding while the list is reordered.
    internal void ReorderTrayPins()
    {
        if (_loadingTrayPins) return;
        var keys = CurrentSettings.TrayOnBar;
        var ordered = new List<TrayPinVm>(_trayPins.Count);
        foreach (string key in keys)
        {
            foreach (var vm in _trayPins)
            {
                if (vm.Checked && string.Equals(vm.Key, key, StringComparison.OrdinalIgnoreCase))
                {
                    ordered.Add(vm);
                    break;
                }
            }
        }
        foreach (var vm in _trayPins)
            if (vm.Checked && !ordered.Contains(vm)) ordered.Add(vm);
        foreach (var vm in _trayPins)
            if (!vm.Checked) ordered.Add(vm);
        for (int i = 0; i < ordered.Count; ++i)
        {
            int current = _trayPins.IndexOf(ordered[i]);
            if (current != i) _trayPins.Move(current, i);
        }
    }

    // A completed drag reorders the visible list; persist only the checked keys in that
    // order, then normalise checked-first so unpinned entries stay below.
    private void ApplyTrayPinOrder()
    {
        if (_loadingTrayPins) return;
        var keys = new List<string>();
        foreach (var vm in _trayPins)
        {
            if (vm.Checked && !keys.Contains(vm.Key, StringComparer.OrdinalIgnoreCase))
                keys.Add(vm.Key);
        }
        if (keys.SequenceEqual(CurrentSettings.TrayOnBar, StringComparer.OrdinalIgnoreCase))
        {
            ReorderTrayPins();
            return;
        }
        CurrentSettings.TrayOnBar = keys;
        ReorderTrayPins();
        TrayPinChanged();
    }

    private void OnTrayPinDragCompleted(ListViewBase sender, DragItemsCompletedEventArgs e) => ApplyTrayPinOrder();

    // Ask the core for the live icons when the Tray page opens. Without the core there is no
    // way to enumerate its tray icons, so show the hint instead of an empty list.
    internal async void RefreshTrayPins()
    {
        var icons = await _client.TrayIconsAsync();
        if (icons == null)
        {
            _loadingTrayPins = true;
            _trayPins.Clear();
            TrayPinList.Visibility = Visibility.Collapsed;
            TrayPinEmpty.Visibility = Visibility.Visible;
            _loadingTrayPins = false;
            return;
        }
        _loadingTrayPins = true;
        _trayPins.Clear();
        foreach (var icon in icons)
            _trayPins.Add(new TrayPinVm(this, icon.Key, icon.Name));
        TrayPinList.Visibility = Visibility.Visible;
        TrayPinEmpty.Visibility = Visibility.Collapsed;
        _loadingTrayPins = false;
        ReorderTrayPins();
    }
}
