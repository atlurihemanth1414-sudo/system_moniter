// sysmon-tracker: Background daemon for accurate screen time tracking
// Runs independently of the System Monitor GUI
// Records focused app + idle detection to SQLite

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <chrono>
#include <thread>
#include <algorithm>
#include <cstring>
#include <csignal>
#include <sys/stat.h>
#include <unistd.h>
#include <pwd.h>
#include <unordered_map>
#include <vector>

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/extensions/scrnsaver.h>

// We use raw SQLite3 instead of Qt to keep the daemon lightweight
#include <sqlite3.h>

// ─── Globals ────────────────────────────────────────────────────

static volatile bool running = true;
static const int TICK_MS = 1000; // Check every 1 second

// REMOVED: IDLE_THRESHOLD_MS — idle time is no longer used to stop counting.
// Mobile-style tracking: screen ON = time counted, screen BLANKED/LOCKED = stop.

void sigHandler(int) { running = false; }

// ─── App Name Normalization ─────────────────────────────────────

std::string normalize(const std::string &name) {
    std::string n = name;
    for (auto &c : n) c = tolower(c);

    if (n.find("brave") != std::string::npos) return "brave";
    if (n.find("firefox") != std::string::npos) return "firefox";
    if (n.find("chrome") != std::string::npos && n.find("chromium") == std::string::npos) return "google-chrome";
    if (n.find("chromium") != std::string::npos) return "chromium";
    if (n == "code" || n.find("code") == 0) return "vscode";
    if (n.find("slack") != std::string::npos) return "slack";
    if (n.find("discord") != std::string::npos) return "discord";
    if (n.find("spotify") != std::string::npos) return "spotify";
    if (n.find("telegram") != std::string::npos) return "telegram";
    if (n.find("thunderbird") != std::string::npos) return "thunderbird";
    if (n.find("libreoffice") != std::string::npos) return "libreoffice";
    if (n.find("gimp") != std::string::npos) return "gimp";
    if (n.find("vlc") != std::string::npos) return "vlc";
    if (n.find("steam") != std::string::npos) return "steam";
    if (n.find("nemo") != std::string::npos) return "nemo";
    if (n.find("nautilus") != std::string::npos) return "nautilus";
    if (n.find("cinnamon") != std::string::npos) return "cinnamon";
    if (n.find("gnome-terminal") != std::string::npos) return "terminal";
    if (n.find("xterm") != std::string::npos) return "terminal";
    if (n.find("konsole") != std::string::npos) return "terminal";
    if (n.find("tilix") != std::string::npos) return "terminal";
    if (n.find("alacritty") != std::string::npos) return "terminal";
    if (n.find("kitty") != std::string::npos) return "terminal";
    if (n.find("gnome-system") != std::string::npos) return "gnome-system-monitor";
    if (n.find("systemmonitor") != std::string::npos) return "system monitor";
    if (n.find("microsoft-edge") != std::string::npos || n.find("msedge") != std::string::npos) return "microsoft-edge";
    if (n.find("obs") != std::string::npos) return "obs-studio";
    if (n.find("zoom") != std::string::npos) return "zoom";
    if (n.find("teams") != std::string::npos) return "teams";
    return name;
}

std::string executeCommand(const std::string &cmd) {
    std::string result;
    FILE *fp = popen(cmd.c_str(), "r");
    if (fp) {
        char buf[256];
        while (fgets(buf, sizeof(buf), fp)) result += buf;
        pclose(fp);
    }
    // Trim whitespace
    result.erase(result.find_last_not_of(" \n\r\t")+1);
    return result;
}

// ─── Wayland: Get Focused App via GNOME Extension ─────────────

std::string getWaylandFocusedApp() {
    // Only try if on GNOME
    const char *desktop = getenv("XDG_CURRENT_DESKTOP");
    if (!desktop || std::string(desktop).find("GNOME") == std::string::npos) return "";

    // Call our GNOME Shell extension
    std::string out = executeCommand(
        "gdbus call --session "
        "--dest com.antigravity.SystemMonitor "
        "--object-path /com/antigravity/SystemMonitor "
        "--method com.antigravity.SystemMonitor.GetActiveApp "
        "2>/dev/null");
    
    // Output format: ('ClassName',)
    if (out.length() > 2) {
        size_t start = out.find("'");
        if (start != std::string::npos) {
            size_t end = out.find("'", start + 1);
            if (end != std::string::npos && end > start + 1) {
                return normalize(out.substr(start + 1, end - start - 1));
            }
        }
    }
    return "";
}

// ─── X11: Screen Blanked Check ──────────────────────────────────
bool isScreenBlanked(Display *dpy) {
    // 1. Try GNOME Idle Monitor first (Wayland native)
    std::string idleOut = executeCommand("busctl --user call org.gnome.Mutter.IdleMonitor /org/gnome/Mutter/IdleMonitor/Core org.gnome.Mutter.IdleMonitor GetIdletime 2>/dev/null");
    if (idleOut.length() > 2) {
        // Output: t 12345 (micros)
        std::stringstream ss(idleOut.substr(2));
        unsigned long idleMs;
        if (ss >> idleMs) {
            // Check if screen is locked via SessionManager
            std::string locked = executeCommand("gsettings get org.gnome.desktop.screensaver lock-enabled 2>/dev/null");
            std::string state = executeCommand("gdbus call --session --dest org.gnome.ScreenSaver --object-path /org/gnome/ScreenSaver --method org.gnome.ScreenSaver.GetActive 2>/dev/null");
            if (state.find("true") != std::string::npos) return true;
        }
    }

    // 2. Fall back to X11 extensions
    if (!dpy) return false;
    int eventBase, errorBase;
    if (!XScreenSaverQueryExtension(dpy, &eventBase, &errorBase))
        return false; // Extension absent — assume screen is on

    XScreenSaverInfo *info = XScreenSaverAllocInfo();
    if (!info) return false;

    XScreenSaverQueryInfo(dpy, DefaultRootWindow(dpy), info);
    int state = info->state;
    XFree(info);

    return (state == ScreenSaverOn || state == ScreenSaverCycle);
}

// ─── X11: Get Focused App ───────────────────────────────────────

std::string getFocusedApp(Display *dpy) {
    // 1. Tier 1: GNOME Shell Extension (Most accurate if loaded)
    std::string wayApp = getWaylandFocusedApp();
    if (!wayApp.empty()) return wayApp;

    // 2. Tier 2: X11 / XWayland via _NET_ACTIVE_WINDOW
    if (dpy) {
        if (!isScreenBlanked(dpy)) {
            Window activeWin = 0;
            Atom netActiveAtom = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", 0);
            if (netActiveAtom != 0) {
                Atom actualType;
                int actualFormat;
                unsigned long nItems, bytesAfter;
                unsigned char *prop = nullptr;
                if (XGetWindowProperty(dpy, DefaultRootWindow(dpy), netActiveAtom,
                                       0, 1, 0, XA_WINDOW,
                                       &actualType, &actualFormat,
                                       &nItems, &bytesAfter, &prop) == Success && prop) {
                    activeWin = *reinterpret_cast<Window*>(prop);
                    XFree(prop);
                }
            }

            if (activeWin == 0) {
                int revert;
                XGetInputFocus(dpy, &activeWin, &revert);
            }

            if (activeWin > 1) {
                Atom wmClass = XInternAtom(dpy, "WM_CLASS", 0);
                Window current = activeWin;
                Window root = DefaultRootWindow(dpy);
                Window parent;
                Window *children;
                unsigned int nChildren;

                for (int depth = 0; depth < 20; ++depth) {
                    Atom actualType;
                    int actualFormat;
                    unsigned long nItems, bytesAfter;
                    unsigned char *prop = nullptr;

                    if (XGetWindowProperty(dpy, current, wmClass, 0, 1024, 0,
                                           XA_STRING, &actualType, &actualFormat,
                                           &nItems, &bytesAfter, &prop) == Success && prop && nItems > 0) {
                        std::string instance(reinterpret_cast<char*>(prop));
                        std::string className;
                        if (nItems > instance.length() + 1)
                            className = std::string(reinterpret_cast<char*>(prop) + instance.length() + 1);
                        XFree(prop);
                        return normalize(className.empty() ? instance : className);
                    }
                    if (prop) XFree(prop);

                    if (!XQueryTree(dpy, current, &root, &parent, &children, &nChildren)) break;
                    if (children) XFree(children);
                    if (parent == root || parent == current) break;
                    current = parent;
                }
            }
        }
    }

    // 3. Tier 3: Wayland Heuristic (Fallback for native apps)
    static std::unordered_map<int, unsigned long long> lastCpuTimes;
    int winnerPid = -1;
    unsigned long long maxDelta = 0;

    // Candidates: Apps with libwayland-client or libxcb loaded
    FILE *fp = popen("grep -l \"libwayland-client\\|libxcb\" /proc/*/maps 2>/dev/null | cut -d'/' -f3", "r");
    if (fp) {
        char buf[64];
        while (fgets(buf, sizeof(buf), fp)) {
            int pid = atoi(buf);
            if (pid <= 100) continue;

            std::string statFile = "/proc/" + std::to_string(pid) + "/stat";
            std::ifstream s(statFile);
            if (!s.is_open()) continue;
            std::string tmp;
            for (int i = 0; i < 13; ++i) s >> tmp;
            unsigned long long utime, stime;
            if (s >> utime >> stime) {
                unsigned long long total = utime + stime;
                if (lastCpuTimes.count(pid)) {
                    unsigned long long delta = (total >= lastCpuTimes[pid]) ? total - lastCpuTimes[pid] : 0;
                    if (delta > maxDelta) {
                        maxDelta = delta;
                        winnerPid = pid;
                    }
                }
                lastCpuTimes[pid] = total;
            }
        }
        pclose(fp);
    }

    if (winnerPid > 0 && maxDelta > 0) {
        std::string commFile = "/proc/" + std::to_string(winnerPid) + "/comm";
        std::ifstream c(commFile);
        std::string name;
        if (std::getline(c, name) && !name.empty()) {
            if (name != "gnome-shell" && name != "mutter") {
                return normalize(name);
            }
        }
    }

    return "";
}

// Database

std::string getDbPath() {
    const char *home = getenv("HOME");
    if (!home) {
        struct passwd *pw = getpwuid(getuid());
        home = pw ? pw->pw_dir : "/tmp";
    }
    std::string dir = std::string(home) + "/.local/share/SystemMonitor";
    mkdir(dir.c_str(), 0755);
    return dir + "/sysmon.db";
}

sqlite3* openDb() {
    sqlite3 *db = nullptr;
    std::string path = getDbPath();
    if (sqlite3_open(path.c_str(), &db) != SQLITE_OK) {
        std::cerr << "Failed to open DB: " << sqlite3_errmsg(db) << std::endl;
        return nullptr;
    }

    // Create table if needed
    const char *sql =
        "CREATE TABLE IF NOT EXISTS screen_time ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  app_name TEXT NOT NULL,"
        "  date TEXT NOT NULL,"
        "  seconds INTEGER NOT NULL DEFAULT 0,"
        "  UNIQUE(app_name, date)"
        ");"
        "CREATE INDEX IF NOT EXISTS idx_st_date ON screen_time(date);";

    char *err = nullptr;
    sqlite3_exec(db, sql, nullptr, nullptr, &err);
    if (err) {
        std::cerr << "SQL error: " << err << std::endl;
        sqlite3_free(err);
    }

    // WAL mode for better concurrent access with GUI
    sqlite3_exec(db, "PRAGMA journal_mode=WAL;", nullptr, nullptr, nullptr);

    return db;
}

void recordTime(sqlite3 *db, const std::string &app, const std::string &date, int seconds) {
    if (app.empty() || seconds <= 0) return;

    const char *sql =
        "INSERT INTO screen_time (app_name, date, seconds) "
        "VALUES (?, ?, ?) "
        "ON CONFLICT(app_name, date) DO UPDATE SET seconds = seconds + ?;";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return;

    sqlite3_bind_text(stmt, 1, app.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, date.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 3, seconds);
    sqlite3_bind_int(stmt, 4, seconds);

    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

// ─── Get Current Date ───────────────────────────────────────────

std::string getCurrentDate() {
    time_t now = time(nullptr);
    struct tm *t = localtime(&now);
    char buf[11];
    strftime(buf, sizeof(buf), "%Y-%m-%d", t);
    return std::string(buf);
}

// ─── Main Loop ──────────────────────────────────────────────────

int main() {
    signal(SIGINT, sigHandler);
    signal(SIGTERM, sigHandler);

    // Open X11 display (for fallback support)
    Display *dpy = XOpenDisplay(nullptr);
    if (!dpy) {
        std::cerr << "Warning: Cannot open X display. Defaulting to Wayland tracking." << std::endl;
    }

    // Open database
    sqlite3 *db = openDb();
    if (!db) {
        if (dpy) XCloseDisplay(dpy);
        return 1;
    }

    std::cout << "sysmon-tracker started (PID " << getpid() << ")" << std::endl;
    std::cout << "DB: " << getDbPath() << std::endl;
    std::cout << "Mode: screen-state (tracks during passive use like video watching)" << std::endl;

    auto lastTick = std::chrono::steady_clock::now();
    std::string lastApp;
    int accumSeconds = 0;
    std::string lastDate = getCurrentDate();

    while (running) {
        std::this_thread::sleep_for(std::chrono::milliseconds(TICK_MS));

        auto now = std::chrono::steady_clock::now();
        int elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - lastTick).count();
        lastTick = now;

        // Check if date changed (midnight rollover)
        std::string today = getCurrentDate();
        if (today != lastDate) {
            // Flush accumulated time for previous day
            if (!lastApp.empty() && accumSeconds > 0) {
                recordTime(db, lastApp, lastDate, accumSeconds);
                accumSeconds = 0;
            }
            lastDate = today;
        }

        // FIX: Only pause tracking when the screen is actually blanked or locked.
        // Replaces the old idle-time threshold that broke passive video watching.
        if (isScreenBlanked(dpy)) {
            if (!lastApp.empty() && accumSeconds > 0) {
                recordTime(db, lastApp, today, accumSeconds);
                accumSeconds = 0;
            }
            lastApp.clear();
            continue;
        }

        // Get focused app
        std::string app = getFocusedApp(dpy);
        if (app.empty()) {
            // No focused window (maybe switching desktops etc.)
            if (!lastApp.empty() && accumSeconds > 0) {
                recordTime(db, lastApp, today, accumSeconds);
                accumSeconds = 0;
            }
            lastApp.clear();
            continue;
        }

        // Same app as before?
        if (app == lastApp) {
            accumSeconds += elapsed;
            // Flush every 10 seconds to keep DB relatively current
            if (accumSeconds >= 10) {
                recordTime(db, app, today, accumSeconds);
                accumSeconds = 0;
            }
        } else {
            // App changed — flush old, start new
            if (!lastApp.empty() && accumSeconds > 0) {
                recordTime(db, lastApp, today, accumSeconds);
            }
            lastApp = app;
            accumSeconds = elapsed;
        }
    }

    // Final flush
    if (!lastApp.empty() && accumSeconds > 0) {
        recordTime(db, lastApp, getCurrentDate(), accumSeconds);
    }

    sqlite3_close(db);
    if (dpy) XCloseDisplay(dpy);

    std::cout << "sysmon-tracker stopped." << std::endl;
    return 0;
}