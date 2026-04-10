#!/bin/bash
set -e

echo "=== Installing sysmon-tracker daemon ==="

# 1. Install GNOME Shell Extension (for Wayland tracking)
echo "[1/5] Installing GNOME Shell Extension..."
EXT_DIR=~/.local/share/gnome-shell/extensions/sysmon-helper@antigravity.ai
mkdir -p "$EXT_DIR"
cp .local/share/gnome-shell/extensions/sysmon-helper@antigravity.ai/* "$EXT_DIR/" 2>/dev/null || true
# If we are in the source dir, we might need to copy from there
if [ -d "extensions/sysmon-helper@antigravity.ai" ]; then
    cp -r extensions/sysmon-helper@antigravity.ai/* "$EXT_DIR/"
fi

# Enable extension
if command -v gnome-extensions >/dev/null; then
    gnome-extensions enable sysmon-helper@antigravity.ai 2>/dev/null || echo "Note: Please enable 'System Monitor Helper' in GNOME Extensions app manualy if it fails."
fi

# 2. Build the daemon
echo "[2/5] Building daemon..."
cd "$(dirname "$0")"
mkdir -p build-daemon
cd build-daemon
g++ -std=c++17 -O2 -o sysmon-tracker ../src/daemon/sysmon-tracker.cpp \
    -lX11 -lXss -lsqlite3 -lpthread
cd ..

# Install binary
echo "[3/5] Installing binary..."
mkdir -p ~/.local/bin
cp build-daemon/sysmon-tracker ~/.local/bin/sysmon-tracker
chmod +x ~/.local/bin/sysmon-tracker

# Install systemd service
echo "[4/5] Installing systemd service..."
mkdir -p ~/.config/systemd/user
cp sysmon-tracker.service ~/.config/systemd/user/sysmon-tracker.service

# Enable and start
echo "[5/5] Enabling and starting service..."
systemctl --user daemon-reload
systemctl --user enable sysmon-tracker.service
systemctl --user start sysmon-tracker.service

echo ""
echo "=== Done! ==="
echo "Status: $(systemctl --user is-active sysmon-tracker.service)"
echo ""
echo "Useful commands:"
echo "  systemctl --user status sysmon-tracker    # Check status"
echo "  journalctl --user -u sysmon-tracker -f    # View logs"
echo "  systemctl --user stop sysmon-tracker      # Stop"
echo "  systemctl --user restart sysmon-tracker   # Restart"