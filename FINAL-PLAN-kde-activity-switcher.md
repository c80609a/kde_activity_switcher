# FINAL-PLAN — KDE Activity Switcher

**Slug:** `kde-activity-switcher`
**Stack:** C++17 + Qt 5.12 (Core, Gui, Widgets, DBus, X11Extras) + Xlib. Build: CMake.
**Target env:** Kubuntu 20.04, KDE Plasma 5.18, Qt 5.12.8, X11 session. 3 monitors (DP-2, HDMI-0, DP-4), show overlay on HDMI-0 (x=2560..5120, y=0..1440).

**Deviations from TODO.md resolved by user CLARIFY answers:**
- Target monitor: TODO.md:61 says "KDE screen #2"; user Q2 clarified: **`HDMI-0` by name** (middle screen at x=2560). Plan uses name-based lookup.
- MRU seed order: TODO.md:73-74 implies seed reflects activation history; user Q4 chose **`[current, …rest in ListActivities() order]`** since no prior history exists on process start. Plan seeds per Q4.
- Activities filter: TODO.md silent; user Q3 chose **state=Running (state=2) only**.

## Revision notes (iteration 2 — addresses Integration + Second Opinion findings)

- Step 2 (ActivityService): adds `muteNextChange` mechanism so our own `setCurrent()` doesn't trigger a duplicate MRU promote via DBus signal.
- Step 4 (HotkeyController): adds `XkbSetDetectableAutoRepeat` to prevent selection jitter from X11 key auto-repeat. Adds synchronous `XGrabKeyboard` call inside the event filter before returning, closing the initial-press race. Adds destructor ungrab + `QCoreApplication::aboutToQuit` cleanup.
- Step 5 (PickerStateMachine): explicit slot methods added to public API. Adds exception-safe reaction invocation.
- Step 6 (PickerOverlay): adds icon pre-warm at startup; adds `layout()->activate()` before geometry query; label width = icon row width (TODO.md:67).
- Step 8 (ActivitySwitcherApp): snapshots `items()` once at chord-pressed time; adds single-instance `QLockFile` guard at main startup.
- Step 9: DBus-availability wait-and-retry moved to main startup path (not just fallback).
- E2E: adds label update + label width + SIGTERM + BadAccess coverage.

## Revision notes (iteration 3 — addresses Second Opinion v2 findings)

- Lock file path moved from `/tmp` to `QStandardPaths::RuntimeLocation` (`/run/user/$UID/...`) with `GenericConfigLocation` fallback — avoids cross-user collision on multi-user hosts (N1).
- `XGrabKeyboard` return value now checked; if not `GrabSuccess` (e.g. another client holds an active X grab), log warning and stay in Idle state — no orphaned BothPressed with no events (N4).
- `XGrabKey` BadAccess path now `exit(1)` instead of "process continues" — aligns with E2E step 15 and avoids zombie-with-dead-hotkey (N6).
- `waitUntilAvailable` polling primitive pinned: synchronous `QThread::msleep(200)` loop BEFORE `exec()`; not a `QTimer` with nested event loop (N2 clarification).

## Architecture (SRP)

```
main.cpp
  ActivitySwitcherApp   — composition root, wires signals/slots, owns all components
    ActivityService     — QDBusInterface wrapper for org.kde.ActivityManager.Activities
    MruModel            — in-memory MRU list of Activity; seed + rotate + sync-with-DBus
    HotkeyController    — X11 XGrabKey on (Super+grave); XGrabKeyboard while picker active
    PickerStateMachine  — 3 states; fires named reactions registered at wiring time
    PickerOverlay       — QWidget frameless+Tool+X11BypassWM; icon row + label
    OverlayPositioner   — centers overlay on HDMI-0 screen
    AppConfig           — constants (target monitor name, icon size, timings)
```

**SRP key:** `PickerStateMachine::onAllReleased(std::vector<std::function<void()>>)` — list of reactions registered at wiring time. User can comment/add one line in `ActivitySwitcherApp::wire()` to change composition of the `on_release` reaction. (TODO.md:82-85)

## Files (new)

```
CMakeLists.txt
README.md
autostart/kde-activity-switcher.desktop
src/main.cpp
src/ActivitySwitcherApp.hpp / .cpp
src/ActivityService.hpp / .cpp
src/MruModel.hpp / .cpp
src/HotkeyController.hpp / .cpp
src/PickerStateMachine.hpp / .cpp
src/PickerOverlay.hpp / .cpp
src/OverlayPositioner.hpp / .cpp
src/AppConfig.hpp
tests/CMakeLists.txt
tests/test_MruModel.cpp
tests/test_PickerStateMachine.cpp
```

---

## Step 1 — Project scaffold + CMake + deps + "hello world" binary

**Do:** Install missing system packages; create `CMakeLists.txt`; create `src/main.cpp` that opens a `QApplication`, prints screen list, exits. Verify build + run.

**Files:** `CMakeLists.txt`, `src/main.cpp`

**Complexity:** simple

**Claims:**
- fact: `qtbase5-dev` installed (5.12.8). — apt spike output line "Installed: 5.12.8+dfsg-0ubuntu2.1"
- fact: `libqt5x11extras5-dev` NOT installed but available. — apt spike "Installed: (none), Candidate: 5.12.8-0ubuntu1"
- fact: `libx11-dev` installed. — apt spike "Installed: 2:1.6.9-2ubuntu1.6"
- fact: CMake 4.2 + g++ 9.4 present. — spike output
- design_bet: `find_package(Qt5 COMPONENTS Core Gui Widgets DBus X11Extras REQUIRED)` + `find_package(X11 REQUIRED)` resolves on this system after `apt install libqt5x11extras5-dev`.
  - assumption: Qt5X11Extras CMake config file ships with `libqt5x11extras5-dev`.
  - validation_plan: Run `apt-file list libqt5x11extras5-dev | grep Qt5X11Extras` after install; confirm `cmake` configure succeeds.
  - blast_radius: Build-only; no runtime effect if wrong.
- strategic: Use CMake over qmake.
  - rationale: CMake is the KDE/Qt modern standard; better multi-target support; matches KDE Frameworks pattern.
  - alternatives_considered: qmake (simpler for tiny projects, but weaker test integration); Meson (would require extra toolchain install).

**Acceptance criteria:**
- static: `cmake -S . -B build && cmake --build build` succeeds with no warnings at `-Wall -Wextra`.
- unit: `./build/kde-activity-switcher --list-screens` prints 3 lines incl. `HDMI-0 2560x1440 at (2560,0)`.
- e2e: (covered in Step 9 wiring).

**Failure mode:** Qt5X11Extras CMake config not found.
**Fallback:** `apt install libqt5x11extras5-dev` and re-configure.
**Checkpoint:** true
**Depends on:** —

---

## Step 2 — `ActivityService` (DBus wrapper)

**Do:** Thin class around `QDBusInterface("org.kde.ActivityManager", "/ActivityManager/Activities", "org.kde.ActivityManager.Activities")`. API:
```cpp
struct Activity { QString id; QString name; QString icon; };
QList<Activity> listRunning();          // state=2 only
QString currentId();
void setCurrent(const QString& id);     // internally sets pendingOwnChange_ = id
bool waitUntilAvailable(int timeoutMs = 10000);  // poll for DBus service on startup
// signals:
void currentActivityChanged(QString id);         // ONLY fires for external changes
```

Internally call `ListActivities(int state)` with `state=2` (Running), then per-id `ActivityName`, `ActivityIcon`. Connect to `CurrentActivityChanged` DBus signal on a private slot `onDBusCurrentActivityChanged(QString)`; this slot checks `pendingOwnChange_`: if it matches the incoming id, consume it (clear + don't emit). Otherwise emit `currentActivityChanged`. This ensures we never see our own writes echoed back as MRU disturbances.

`waitUntilAvailable`: synchronous loop — `while (deadline not reached) { if (QDBusConnection::sessionBus().interface()->isServiceRegistered("org.kde.ActivityManager")) return true; QThread::msleep(200); }`. Called from `main.cpp` BEFORE `QApplication::exec()` runs, so no nested event-loop reentrancy; `isServiceRegistered` is a synchronous DBus call and `msleep` is a plain thread sleep. Used to handle the KDE autostart-phase-2 race where our process starts before `kactivitymanagerd`.

**Files:** `src/ActivityService.hpp`, `src/ActivityService.cpp`

**Complexity:** simple

**Claims:**
- fact: DBus service `org.kde.ActivityManager` at path `/ActivityManager/Activities` with interface `org.kde.ActivityManager.Activities` exposes: `ListActivities(int state) -> QStringList`, `CurrentActivity() -> QString`, `SetCurrentActivity(QString) -> bool`, `ActivityName(QString) -> QString`, `ActivityIcon(QString) -> QString`, signal `CurrentActivityChanged(QString)`. — spike:qdbus-introspection (recorded in forge research phase)
- fact: User has 10 activities; current = `258267ed-...`. — spike:current-activity
- design_bet: Activity `state=2` means "Running".
  - assumption: KDE ActivityManager `int state` enum: Running=2, Starting=1, Stopping=3, Stopped=4 (KDE convention).
  - validation_plan: Compare `ListActivities()` (all) vs `ListActivities(2)` on dev machine; user has 10 activities — verify filtered set matches user's mental model of "running".
  - blast_radius: If wrong state value, list may be empty or show stopped activities; easily fixed by changing constant.
- strategic: One service class, not split per-endpoint.
  - rationale: DBus interface is a cohesive unit; splitting would leak DBus details to callers.
  - alternatives_considered: Free functions (harder to mock for tests); per-method classes (over-decomposed).

**Acceptance criteria:**
- static: compiles; `Q_OBJECT` properly moc'd; no linker errors.
- unit: Build a `--probe-activities` CLI mode; it prints `listRunning()` count and current id; calls `setCurrent(otherId)`, verifies `currentActivityChanged` does NOT fire for that self-change (mute working); then expect external `qdbus ... SetCurrentActivity ...` from a shell background call to trigger the signal.
- e2e: covered in Step 9.

**Failure mode:** `ListActivities(2)` returns empty (state constant wrong).
**Fallback:** Try `ListActivities()` unfiltered; log states of each via `ActivityState(id)` to derive correct enum value.
**Checkpoint:** true
**Depends on:** Step 1

**Added claims (iteration 2):**
- design_bet: `pendingOwnChange_` suppression of self-echo signal is sufficient under single-threaded Qt event loop.
  - assumption: DBus signals from self-initiated `SetCurrentActivity` are delivered synchronously on return? No — DBus call is async. But since the ONLY state change we make is via our own setCurrent, and we never call setCurrent twice without awaiting between them, a single `QString pendingOwnChange_` is sufficient. Race window is limited to the id we expect vs the id we receive.
  - validation_plan: Unit test: `setCurrent(X)` then immediately `setCurrent(Y)` → verify no signal fires for either. (Edge case: if user switches externally between our two calls — very rare since chord-release fires one setCurrent per invocation.)
  - blast_radius: Worst case → mispromote in MRU; observable in UI, no data loss.

---

## Step 3 — `MruModel`

**Do:** In-memory `QList<Activity>` ordered MRU-first. API:
```cpp
void seed(QList<Activity> all, QString currentId);      // current at [0], rest in ListActivities order
QList<Activity> items() const;
void promote(QString id);                                // move id to front
void onExternalActivityChanged(QString id);              // from ActivityService signal — promote(id)
int indexOf(QString id) const;
```

**Files:** `src/MruModel.hpp`, `src/MruModel.cpp`

**Complexity:** simple

**Claims:**
- fact: TODO.md requires MRU order "самое свежее — первое". — TODO.md:73
- fact: TODO.md requires pre-select 2nd item on show (index 1). — TODO.md:26-27
- fact: TODO.md says "массив хранится в памяти менеджера" — no persistence required. — TODO.md:73
- strategic: Seed per user Q4 (`[current, …rest in ListActivities() order]`), not reverse-chronological activation order.
  - rationale: TODO.md:74 mentions Z-order-style activation history but on a cold start we have no history. User explicitly chose option (a) in CLARIFY — prefer honesty about absence of prior-history data over fabricating one.
  - alternatives_considered: Persist MRU to QSettings across restarts (rejected by TODO.md:73); seed with arbitrary initial order (worse UX on first invocation).
- design_bet: Track external activity changes (via DBus signal muted against self-writes upstream in `ActivityService`) so MRU stays in sync when user switches activity through other channels (krunner, task bar, another global shortcut).
  - assumption: `ActivityService::currentActivityChanged` only fires for external changes (mute mechanism in Step 2).
  - validation_plan: Probe mode — call `setCurrent(X)` then watch MRU; no reorder expected. Then run `qdbus ... SetCurrentActivity <Y>` from a separate shell; MRU front must become Y.
  - blast_radius: If mute fails — visible duplicate promote, but MRU still converges to correct state on next chord. No data loss.
- strategic: Keep model in pure-memory (no QSettings / file write).
  - rationale: TODO.md explicitly says memory-only; avoid lifecycle complexity.
  - alternatives_considered: QSettings persistence (rejected per TODO).

**Acceptance criteria:**
- static: compiles clean.
- unit: `tests/test_MruModel.cpp`: seed(ABCDE, current=C) → [C,A,B,D,E]; promote(D) → [D,C,A,B,E]; promote(D) again → unchanged; indexOf returns correct.
- e2e: covered in Step 9.

**Failure mode:** External DBus signal arrives mid-chord (overlay shown), shifting MRU under the state machine.
**Fallback:** State machine operates on the snapshot taken at `beginChord()` (Step 5), not on live `mru.items()`; MRU mutations by external signals don't disturb the in-flight chord.
**Checkpoint:** false
**Depends on:** Step 2 (for `Activity` type)

---

## Step 4 — `HotkeyController` (X11 grab)

**Do:** Class owning `Display*` via `QX11Info::display()`. At construct time:

1. Call `XkbSetDetectableAutoRepeat(display, True, nullptr)` — X11 will then suppress synthetic KeyRelease/KeyPress pairs during auto-repeat of a held key. Without this, holding `~` generates a stream of press/release events that would oscillate the state machine. This is the same mechanism `xev` uses when reporting "held".
2. `XGrabKey(display, keycode=49, modifiers=Mod4Mask, root, owner_events=False, pointer_mode=GrabModeAsync, keyboard_mode=GrabModeAsync)` plus 3 variants with Mod4Mask|LockMask, Mod4Mask|Mod2Mask, Mod4Mask|LockMask|Mod2Mask for CapsLock/NumLock robustness. `owner_events=False` is deliberate — ensures key events during our grab are delivered to us regardless of keyboard focus.
3. Install X11 event filter via `QCoreApplication::installNativeEventFilter(this)` (the class implements `QAbstractNativeEventFilter`).
4. Handle `XCB_KEY_PRESS`/`XCB_KEY_RELEASE` for keycodes 49 and 133.

Event filter pseudocode:
```cpp
bool nativeEventFilter(const QByteArray& t, void* msg, long*) override {
    if (t != "xcb_generic_event_t") return false;
    auto* ev = static_cast<xcb_generic_event_t*>(msg);
    const uint8_t type = ev->response_type & ~0x80;
    if (type == XCB_KEY_PRESS) {
        auto* ke = (xcb_key_press_event_t*)ev;
        if (ke->detail == 49 /*grave*/ && (ke->state & XCB_MOD_MASK_4) && !keyboardGrabbed_) {
            // First chord press — immediately active-grab keyboard SYNC to capture
            // the subsequent grave release and re-presses.
            int rc = XGrabKeyboard(display_, root_, False, GrabModeAsync, GrabModeAsync, ke->time);
            if (rc != GrabSuccess) {
                qWarning() << "XGrabKeyboard failed rc=" << rc
                           << "- another X11 client holds a grab; abandoning this chord";
                // Do NOT set keyboardGrabbed_ nor emit chordPressed — state machine stays Idle.
                return true;  // still consume the event; let user retry
            }
            keyboardGrabbed_ = true;
            emit chordPressed();
            return true;
        }
        if (ke->detail == 49 && keyboardGrabbed_) {
            emit tildePressedAgain();
            return true;
        }
    }
    if (type == XCB_KEY_RELEASE) {
        auto* ke = (xcb_key_release_event_t*)ev;
        if (ke->detail == 49 && keyboardGrabbed_) {
            emit tildeReleased();
            return true;
        }
        if (ke->detail == 133 && keyboardGrabbed_) {
            XUngrabKeyboard(display_, ke->time);
            keyboardGrabbed_ = false;
            emit allReleased();
            return true;
        }
    }
    return false;
}
```

Emit Qt signals:
```cpp
void chordPressed();         // Super held + grave first pressed (transitions Idle→BothPressed)
void tildePressedAgain();    // grave re-pressed while Super held (SuperOnly→BothPressed)
void tildeReleased();        // grave released while Super held (BothPressed→SuperOnly)
void allReleased();          // Super released (*→Idle)
```

Destructor + `QCoreApplication::aboutToQuit` handler: if `keyboardGrabbed_`, call `XUngrabKeyboard`; unconditionally call `XUngrabKey` for all 4 registered grabs; `XSync(display, False)`. Guarantees the keyboard is released cleanly even on SIGTERM.

**Files:** `src/HotkeyController.hpp`, `src/HotkeyController.cpp`

**Complexity:** complex (X11 protocol + Qt native-event filter)

**Claims:**
- fact: Keycode 49 corresponds to `grave`/`Cyrillic_io` on both EN and RU layouts on user's machine. — TODO.md:102,131
- fact: Keycode 133 corresponds to `Super_L`. — TODO.md:95,124
- fact: Qt on X11 delivers XCB events through `QAbstractNativeEventFilter::nativeEventFilter(const QByteArray& eventType, void* message, long* result)` where `eventType == "xcb_generic_event_t"`. — Qt 5.12 docs (well-established API).
- design_bet: `XGrabKey(root, keycode=49, modifier=Mod4Mask, owner_events=False, sync=Async/Async)` receives chord press events globally; `owner_events=False` ensures delivery to us rather than to the focused window. `XGrabKeyboard` on first chord extends delivery to all subsequent key events for the duration of the chord.
  - assumption: Mod4Mask maps to the Super key on this X11 server.
  - validation_plan: After Step 1, inspect `xmodmap -pm` output; assert `mod4` row contains `Super_L (0x85)` (keycode 133 = 0x85). If not, set modifier mask dynamically from `XGetModifierMapping`.
  - blast_radius: If Mod4 wrong, hotkey doesn't trigger; visible first-run bug, no data loss.
- design_bet: Must register grab for multiple modifier-mask combinations to cover Num/Caps/Scroll lock states.
  - assumption: Common X11 idiom: register for modifier | {0, LockMask, Mod2Mask, LockMask|Mod2Mask}.
  - validation_plan: Toggle NumLock on dev machine, retest hotkey both states.
  - blast_radius: Low — extra `XGrabKey` calls are cheap.
- design_bet: X11 layout switch (EN↔RU) emits keycode 49 for both `grave` and `Cyrillic_io`, so the grab is layout-independent at the keycode level.
  - assumption: User's xev output directly confirms (TODO.md:102, 131).
  - validation_plan: Switch layout manually, re-trigger, assert both paths work.
  - blast_radius: Low.
- design_bet: `XkbSetDetectableAutoRepeat(True)` is supported on the X server.
  - assumption: The Xkb extension is present (standard on Xorg since ~2005).
  - validation_plan: Call returns nonzero on success; if fails, fall back to software-level debouncing (ignore releases that precede a press within 20ms).
  - blast_radius: If unsupported and fallback absent → selection jumps on held chord; visible UI bug, correctable by flag toggle.
- design_bet: Calling `XGrabKeyboard` synchronously within the event filter on the initial chord event closes the race between passive-grab delivery and active grab.
  - assumption: X server processes `XGrabKeyboard` before delivering subsequent queued events to other clients.
  - validation_plan: Test with focused editor — hold chord for 100ms, release — editor must NOT receive a backtick character.
  - blast_radius: If race not closed → focused app gets a spurious backtick. Observable but non-destructive.
- strategic: X11 XGrabKey + XGrabKeyboard, not KGlobalAccel.
  - rationale: KGlobalAccel fires on press only; state machine needs release events with modifier still held — not expressible in KDE shortcut system.
  - alternatives_considered: evdev (requires input group membership — user not in group; rejected); XCB record (read-only, can't suppress `~` from focused app); QShortcut (app-scope only).

**Acceptance criteria:**
- static: compiles clean.
- unit: `--probe-hotkey` CLI mode that prints "chord / tilde-again / tilde-released / all-released" on signals for 60s; manual verify on dev machine.
- e2e: covered in Step 9.

**Failure mode:** `XGrabKey` fails with `BadAccess` (another X client already grabs Super+grave globally).
**Fallback:** Install a temporary X error handler around `XGrabKey` calls; if any registers BadAccess, log clear message ("Super+grave is already grabbed by another client — check KDE System Settings → Shortcuts or another grabbing app") and `std::exit(1)`. Aligns with E2E expectation (step 15) — no zombie process with a dead hotkey.

**Failure mode 2:** `XGrabKeyboard` during chord returns non-`GrabSuccess` (e.g. TeamViewer/Synergy holds an active grab).
**Fallback 2:** Event filter already logs + returns without state-machine transition (see pseudocode). State stays Idle; user's next chord attempt re-tries.

**Checkpoint:** true
**Depends on:** Step 1

---

## Step 5 — `PickerStateMachine`

**Do:** Finite-state machine:
- `Idle` — default.
- `BothPressed` — Super+~ held.
- `SuperOnly` — ~ released, Super held.

Events (from `HotkeyController`): `chordPressed`, `tildePressedAgain`, `tildeReleased`, `allReleased` — wired to explicit public slots on this class.

Transitions (per TODO.md:21-55):
- `Idle` + chordPressed → `BothPressed`; snapshot current items (provided by caller via `beginChord(items)`); fire `onShow` reactions (selectedIndex=1 if ≥2 items else 0).
- `BothPressed` + tildeReleased → `SuperOnly`; no reactions.
- `BothPressed` + allReleased → `Idle`; fire `onRelease` reactions with the snapshot-resolved selected `Activity`.
- `SuperOnly` + tildePressedAgain → `BothPressed`; advance selection (wrap at end — documented interpretation of TODO.md:49); fire `onSelectionChanged`.
- `SuperOnly` + allReleased → `Idle`; fire `onRelease` reactions.
- Any event invalid for the current state → log + ignore.

Public API (slots marked with Qt `public slots:`):
```cpp
// Composition root call to set the snapshot for this invocation.
// Called from a lambda wired to HotkeyController::chordPressed.
void beginChord(const QList<Activity>& items);

public slots:
    void handleChordPressed();         // requires beginChord to have been called first in the same tick
    void handleTildePressedAgain();
    void handleTildeReleased();
    void handleAllReleased();

// Reaction registration (called from wire() at startup):
void addOnShow(std::function<void(int selectedIndex, const QList<Activity>& items)> fn);
void addOnSelectionChanged(std::function<void(int selectedIndex, const Activity& selected)> fn);
void addOnRelease(std::function<void(const Activity& selected)> fn);

// Introspection (for tests):
int currentSelectedIndex() const;
int itemCount() const;
State currentState() const;  // Idle | BothPressed | SuperOnly
```

Reactions are stored in `std::vector<std::function<...>>`. `wire()` in `ActivitySwitcherApp` adds them in the intended order. Commenting out an `addOnRelease(...)` call removes that reaction.

**Reactions receive the `Activity` (not just index)** — snapshot taken at `beginChord()` ensures the id/name/icon remain stable for the duration of the chord, even if DBus `currentActivityChanged` fires from some external source between show and release. This is what makes the SRP "comment out one line" contract safe to use (2nd Opinion finding M9 addressed).

**Exception safety:** each reaction invoked inside `try { fn(...); } catch (const std::exception& e) { qCritical() << "reaction threw:" << e.what(); }`. Prevents one broken reaction from aborting subsequent reactions or terminating the event loop via undefined-behavior exception propagation.

**Files:** `src/PickerStateMachine.hpp`, `src/PickerStateMachine.cpp`

**Complexity:** complex (state machine + reaction registry)

**Claims:**
- fact: State transitions per TODO.md:21-55. — TODO.md
- fact: Selection starts at index 1 ("second activity"). — TODO.md:27
- fact: Each tildePressedAgain advances selection right. — TODO.md:49
- fact: Wrap behavior — TODO.md doesn't say. Interpreting "смещает выделение на одну позицию вправо" as "wraps to start at end".
- design_bet: Wrap at end rather than clamp.
  - assumption: Alt+Tab convention is wrap. User familiar with Alt+Tab.
  - validation_plan: Confirm with user via demo; adding clamp-vs-wrap is a one-line change.
  - blast_radius: Low; one-line change.
- strategic: State machine as explicit class, not nested switch/case in controller.
  - rationale: SRP — TODO.md:81-85 requires ability to change reactions by commenting/adding one line. Reaction registry pattern enables this.
  - alternatives_considered: Qt State Machine Framework (QStateMachine) — overkill for 3 states; hardcoded switches in controller (violates SRP).

**Acceptance criteria:**
- static: compiles clean.
- unit: `tests/test_PickerStateMachine.cpp`:
  - `beginChord([A,B,C,D,E]); handleChordPressed();` → state=BothPressed, selected=1, onShow fired with (1, items).
  - BothPressed → handleTildeReleased → state=SuperOnly, selected unchanged, no reactions fired.
  - SuperOnly → handleTildePressedAgain → state=BothPressed, selected=2, onSelectionChanged fired with (2, items[2]=C).
  - SuperOnly at selected=4 (last) → handleTildePressedAgain → selected=0 (wrap), onSelectionChanged fired with (0, items[0]=A).
  - BothPressed → handleAllReleased → state=Idle, onRelease fired with items[selected].
  - SuperOnly → handleAllReleased → state=Idle, onRelease fired with items[selected].
  - Stale event in wrong state (e.g. handleTildePressedAgain when Idle) → no-op, no reaction fired.
  - Reaction throws `std::runtime_error` → log captured, subsequent reactions still run (exception-safety test).
  - beginChord with empty list → handleChordPressed → state=BothPressed, selected=0 (degenerate case).
  - beginChord with single item → handleChordPressed → selected=0 (no "2nd" exists).
- e2e: covered in "E2E verification scenario" section.

**Failure mode:** Spurious release event mid-chord (X server confused).
**Fallback:** Stale-state event → log and no-op.
**Checkpoint:** true
**Depends on:** Step 1 (uses `Activity` forward-declared; actual include from Step 2's header).

---

## Step 6 — `PickerOverlay` (QWidget)

**Do:** Frameless, always-on-top, sticky-across-desktops QWidget:
```cpp
setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint | Qt::X11BypassWindowManagerHint);
setAttribute(Qt::WA_TranslucentBackground);
setAttribute(Qt::WA_ShowWithoutActivating);
```
Layout: a `QHBoxLayout` of 50x50 icon tiles + 4px gap + selection border (drawn in `paintEvent` — blue 3px outline around selected). A `QLabel` below, spanning the full width of the icon row (TODO.md:67: "общее на всю ширину ряда иконок"), one line, elided text = name of selected activity. Outer layout: `QVBoxLayout` containing the `QHBoxLayout` of icons and the `QLabel`, with the label constrained to `setFixedWidth(iconRowWidth)` after icons are populated. Resize to content. Set `_NET_WM_DESKTOP=0xFFFFFFFF` via `XChangeProperty` to make sticky across all 9 virtual desktops.

API:
```cpp
void prepare(const QList<Activity>& items, int selectedIndex);  // build tiles, sets label, activates layout
void setSelected(int index);                                     // updates border + label text
QSize computedSize() const;                                      // returns sizeHint() AFTER prepare() has run layout->activate()
// show()/hide() inherited from QWidget
void warmIconCache(const QList<Activity>& items);                // called at startup — resolves all icons once to warm theme cache
```

Usage from wire(): `overlay.prepare(items, idx); overlay.move(positioner.centerFor(overlay.computedSize())); overlay.show();` — geometry is set BEFORE show, eliminating the first-frame-at-(0,0) flash (2nd Opinion finding M5 addressed).

Icon resolution order: `QIcon::fromTheme(activity.icon)` → if null, generate a 50x50 `QPixmap` with a solid color + first letter of name.

**Files:** `src/PickerOverlay.hpp`, `src/PickerOverlay.cpp`

**Complexity:** complex (Qt + X11 property setting + custom paint)

**Claims:**
- fact: Icon tile size 50x50 per TODO.md:65. — TODO.md:65
- fact: Icon row horizontal; one-line elided label below. — TODO.md:65-68
- fact: Sticky across all 9 desktops. — TODO.md:62
- fact: Label content = focused activity's name. — TODO.md:68
- design_bet: `Qt::X11BypassWindowManagerHint` + `WA_ShowWithoutActivating` prevents focus-stealing and window-manager decoration; overlay never claims keyboard focus.
  - assumption: KWin (Plasma 5.18) honors these flags on X11.
  - validation_plan: Show overlay while a text editor has focus; type — text must go to editor, not overlay.
  - blast_radius: If fails — overlay steals focus, which breaks the state machine since our X11 grab is already active; observable instantly.
- design_bet: `_NET_WM_DESKTOP = 0xFFFFFFFF` (uint32) via `XChangeProperty(PropModeReplace)` makes window visible on all virtual desktops.
  - assumption: EWMH-compliant; KWin honors it (standard).
  - validation_plan: Show overlay; switch desktop via Ctrl+F2; overlay still visible.
  - blast_radius: Low — if not honored, overlay shows only on current desktop (still usable, cosmetic bug).
- strategic: Custom paint for selection border, not a wrapping QFrame.
  - rationale: Cleaner translucent background; no layout reshuffle on selection change.
  - alternatives_considered: Per-tile QFrame with styleSheet — works but flickers on re-layout.

**Acceptance criteria:**
- static: compiles clean.
- unit: `--probe-overlay` CLI mode shows dummy 5-tile overlay for 3s, then exits. Manual verify.
- e2e: covered in Step 9.

**Failure mode:** Translucent background shows artifacts on non-compositing session.
**Fallback:** Fall back to opaque dark background when compositing disabled (query `KWindowSystem::compositingActive()`).
**Checkpoint:** true
**Depends on:** Step 2 (for `Activity` type)

---

## Step 7 — `OverlayPositioner`

**Do:** Find the `QScreen*` whose `name()` is `"HDMI-0"`. Center overlay within its geometry. If not found (monitor disconnected / renamed), fall back to `QGuiApplication::primaryScreen()` and log a warning.

API:
```cpp
QPoint centerFor(const QSize& overlaySize) const;
```

Read target screen name from `AppConfig::targetScreenName` (default `"HDMI-0"`).

**Files:** `src/OverlayPositioner.hpp`, `src/OverlayPositioner.cpp`, `src/AppConfig.hpp`

**Complexity:** simple

**Claims:**
- fact: Target monitor is HDMI-0 (middle, at (2560,0), 2560x1440). — spike:monitors + user answer Q2
  - Note: TODO.md:61 literally says "номером 2" (KDE index 2); user clarified in Q2 CLARIFY that this means the HDMI-0 screen by name. Plan uses name to be robust against Qt-index shifts on reconnect.
- fact: `QGuiApplication::screens()` returns all screens; `QScreen::name()` returns xrandr output name on X11. — Qt 5.12 docs; confirmed by spike (screens printed as DP-2/HDMI-0/DP-4)
- design_bet: Screen name remains stable across session.
  - assumption: HDMI-0 stays connected and named HDMI-0 in common usage.
  - validation_plan: Log warning if missing; fall back to primary.
  - blast_radius: Low (fallback is visible, not harmful).
- strategic: Name-based lookup, not index-based.
  - rationale: Index can shift when monitors reconnect; name is stable per user answer Q2.
  - alternatives_considered: Qt screen index (fragile).

**Acceptance criteria:**
- static: compiles clean.
- unit: With mocked screen list, centerFor returns a point at x=3840-w/2, y=720-h/2 (HDMI-0 center = (2560+1280, 720)).
- e2e: covered in Step 9.

**Failure mode:** HDMI-0 disconnected.
**Fallback:** primary screen center, log warning once.
**Checkpoint:** false
**Depends on:** Step 1

---

## Step 8 — `ActivitySwitcherApp` + `main.cpp` wiring

**Do:** Composition root:
```cpp
void ActivitySwitcherApp::wire() {
    // MRU seed per user Q4: current at [0], rest in ListActivities() order.
    mru.seed(activityService.listRunning(), activityService.currentId());
    overlay.warmIconCache(mru.items());   // pre-resolve icons to avoid first-chord lag

    // ActivityService only emits for EXTERNAL changes (mute mechanism in Step 2).
    QObject::connect(&activityService, &ActivityService::currentActivityChanged,
                     &mru, &MruModel::onExternalActivityChanged);

    // Chord-pressed: snapshot items ONCE and hand to state machine.
    QObject::connect(&hotkeys, &HotkeyController::chordPressed, [this]{
        sm.beginChord(mru.items());          // snapshot — frozen for this chord invocation
        sm.handleChordPressed();
    });
    QObject::connect(&hotkeys, &HotkeyController::tildePressedAgain,
                     &sm, &PickerStateMachine::handleTildePressedAgain);
    QObject::connect(&hotkeys, &HotkeyController::tildeReleased,
                     &sm, &PickerStateMachine::handleTildeReleased);
    QObject::connect(&hotkeys, &HotkeyController::allReleased,
                     &sm, &PickerStateMachine::handleAllReleased);

    // onShow reactions (run in registration order)
    sm.addOnShow([this](int idx, const QList<Activity>& items){
        overlay.prepare(items, idx);
        overlay.move(positioner.centerFor(overlay.computedSize()));
        overlay.show();
    });

    // onSelectionChanged reactions
    sm.addOnSelectionChanged([this](int idx, const Activity&){ overlay.setSelected(idx); });

    // on_release reactions — EDIT THIS BLOCK to change on-release composition per TODO.md:81-85.
    // Each reaction receives a frozen Activity snapshot from beginChord. Reactions are
    // independent: commenting out a line removes that reaction without affecting the others.
    sm.addOnRelease([this](const Activity&)     { overlay.hide(); });
    sm.addOnRelease([this](const Activity& sel) { mru.promote(sel.id); });
    sm.addOnRelease([this](const Activity& sel) { activityService.setCurrent(sel.id); });
}
```

`main.cpp`:
1. Parse CLI flags (`--list-screens`, `--probe-activities`, `--probe-hotkey`, `--probe-overlay`).
2. `QApplication app(argc, argv);`
3. **Single-instance guard** — use a per-user lock location, not `/tmp` (which is shared across all users on multi-user hosts):
   ```cpp
   QString lockDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
   if (lockDir.isEmpty()) lockDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
   QDir().mkpath(lockDir);
   QLockFile lock(lockDir + "/kde-activity-switcher.lock");
   lock.setStaleLockTime(0);
   if (!lock.tryLock(100)) { qWarning() << "Another instance is already running"; return 1; }
   ```
   Typical resolved path: `/run/user/1000/kde-activity-switcher.lock`.
4. `ActivityService activityService;`
5. `if (!activityService.waitUntilAvailable(10000)) { qCritical() << "DBus org.kde.ActivityManager not available after 10s"; return 1; }` — handles autostart-phase-2 race (addresses M3-adjacent startup concern).
6. Construct `ActivitySwitcherApp`; `app.wire()`; `return QApplication::exec();`.

**Files:** `src/ActivitySwitcherApp.hpp`, `src/ActivitySwitcherApp.cpp`, `src/main.cpp`

**Complexity:** complex

**Claims:**
- fact: TODO.md:81-85 requires on_release composition changeable by editing one line each.
- design_bet: `std::function` registry with call-in-registration-order satisfies SRP requirement.
  - assumption: User will accept 3-line composition block as the canonical edit site.
  - validation_plan: Inline comment above the block stating "edit this block to change on_release composition".
  - blast_radius: N/A (design only).
- strategic: Single composition root (`ActivitySwitcherApp::wire()`), not distributed `connect` calls throughout components.
  - rationale: Keeps components ignorant of each other; only app knows the wiring.
  - alternatives_considered: Signal/slot directly component-to-component (harder to test; violates DIP).

**Acceptance criteria:**
- static: compiles clean.
- unit: wiring itself is not unit-tested (tests cover components); manual smoke via e2e.
- e2e: see E2E section below.

**Failure mode:** Slot ordering issue — overlay hides before mru/activity update.
**Fallback:** Order is explicit in code; fix by reordering lines.
**Checkpoint:** true
**Depends on:** Steps 2,3,4,5,6,7

---

## Step 9 — Autostart `.desktop` + README + install instructions

**Do:** Create `autostart/kde-activity-switcher.desktop`:
```
[Desktop Entry]
Type=Application
Name=KDE Activity Switcher
Exec=/usr/local/bin/kde-activity-switcher
X-KDE-autostart-phase=2
OnlyShowIn=KDE;
X-GNOME-Autostart-enabled=false
```
CMake `install()` targets:
- Binary → `CMAKE_INSTALL_PREFIX/bin` (default `/usr/local/bin`).
- Desktop file → `$HOME/.config/autostart/` (via install step or README command).

Create `README.md` with:
- Dependencies (`apt install qtbase5-dev libqt5x11extras5-dev libx11-dev cmake g++`)
- Build + install steps
- How to enable autostart (copy .desktop file)
- SRP hook location: `src/ActivitySwitcherApp.cpp::wire()` on_release block
- Troubleshooting: BadAccess grab failure → find conflicting global shortcut.

**Files:** `autostart/kde-activity-switcher.desktop`, `README.md`, `CMakeLists.txt` (install section)

**Complexity:** simple

**Claims:**
- fact: KDE session autostart is `$XDG_CONFIG_HOME/autostart/*.desktop` (default `~/.config/autostart/`). — XDG Desktop autostart spec (standard)
- strategic: Don't auto-install to `~/.config/autostart` during `cmake --install`.
  - rationale: Root-vs-user installs can collide; README is the canonical path.
  - alternatives_considered: Auto-install (fragile between sudo/user runs).

**Acceptance criteria:**
- static: `.desktop` file passes `desktop-file-validate` (if available) or manual inspection.
- unit: manual — copy .desktop to `~/.config/autostart/`, log out, log in, verify process is running (`pgrep -af kde-activity-switcher`).
- e2e: see E2E section below.

**Failure mode:** Process starts too early, before DBus `org.kde.ActivityManager` available.
**Fallback:** `X-KDE-autostart-phase=2` (after KDE init); if DBus call fails on startup, retry with exponential backoff for first 10 s.
**Checkpoint:** false
**Depends on:** Step 8

---

## Execution order

Parallel-safe: Steps 2, 3, 4, 6, 7 are independent after Step 1 (only share the `Activity` POD from Step 2's header — produce header first as part of Step 2).

Recommended serial order for TDD clarity: 1 → 2 → 3 → 4 → 5 → 6 → 7 → 8 → 9.

## Rollback strategy

- Up to Step 8, nothing mutates system state — just binary in build/.
- Step 9 copies a `.desktop` file to `~/.config/autostart/`. Rollback = delete it.
- No system file changes; no service registration.

## E2E verification scenario (the ONE flow proving everything works)

Prereq: dev machine with ≥ 2 running activities.

1. Start process: `./build/kde-activity-switcher`.
2. Press `Super+grave` — overlay appears on HDMI-0, centered. Focus on 2nd activity tile. Label text = 2nd activity's name.
3. **Geometry check**: confirm overlay is positioned with its center at approximately (3840, 720) — midpoint of HDMI-0 — and did NOT flash at (0,0) first.
4. **Held-chord stability**: hold the chord for 1 second without re-tapping. Selection MUST NOT advance (tests `XkbSetDetectableAutoRepeat`, M1).
5. **Grab leak check**: while holding chord, open a text editor and observe that NO backtick appears in it (tests the sync-grab race M2).
6. Release `grave`, hold `Super` — overlay stays; no activity switch (verify current activity unchanged via `qdbus org.kde.ActivityManager /ActivityManager/Activities CurrentActivity`).
7. Press `grave` again (Super still held) — selection advances to index 2, **label text updates** to new activity's name, label width still equals icon-row width.
8. Release `Super` — overlay disappears; `CurrentActivity` is now the previously-selected id.
9. Press `Super+grave` once more — new overlay order: previously-selected is now at index 0 (current), previous-current demoted; focus on new index 1.
10. **Layout independence**: switch to RU layout (xkb), repeat step 2 with `Super+ё` — same behavior.
11. **Desktop stickiness**: show overlay (step 2), switch desktop (Ctrl+F2), overlay still visible on current desktop.
12. **External-change mute**: while process is running, run `qdbus org.kde.ActivityManager /ActivityManager/Activities SetCurrentActivity <other-id>` from a separate terminal. Next chord-show must have `<other-id>` at index 0 (MRU updated from external signal). Then verify that after chord-release, we do NOT see duplicate promote (no jitter).
13. **SIGTERM cleanup**: during active chord (keyboard grabbed), send `SIGTERM` to the process. Keyboard MUST return to normal typing in the focused app within 500ms (tests destructor + aboutToQuit ungrab, M7).
14. **Single-instance**: while process is running, start a second instance. Second must exit with code 1 and log "another instance already running". Keyboard grab of the first instance remains working (M3).
15. **BadAccess fallback**: set up a conflicting global shortcut in System Settings → Shortcuts for `Super+grave`, restart the process — it must log a clear error and `exit(1)` cleanly (no zombie with dead hotkey).

## Blast radius

- Scope: one user-space process. No daemons, no system files, no kernel interaction.
- User is not in `input` group — no evdev / no privilege escalation.
- X11 grabs are per-process; released on exit.
- DBus calls target user session bus only.
- Risk: `XGrabKey` BadAccess if another client claims Super+grave → handled with clear log message (fallback).

## Prior institutional context

None — greenfield project. No `.omc/forge.db`, no `CLAUDE.md`, no prior plans. MemPalace deferred (no MCP palace tools loaded in this session).
