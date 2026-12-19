#include "HotkeyController.hpp"
#include "AppConfig.hpp"

#include <QCoreApplication>
#include <QDebug>
#include <QX11Info>

#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <xcb/xcb.h>

namespace {
    static int g_xErrorCount = 0;
    static int (*g_prevHandler)(Display*, XErrorEvent*) = nullptr;

    int xErrorTrap(Display* d, XErrorEvent* e) {
        g_xErrorCount++;
        qWarning() << "X error:" << int(e->error_code)
                   << "request:" << int(e->request_code);
        return 0;
    }

    const unsigned int kLockVariants[] = {
        0,
        LockMask,
        Mod2Mask,
        LockMask | Mod2Mask,
    };
}

HotkeyController::HotkeyController(QObject* parent) : QObject(parent) {
    display_ = QX11Info::display();
    if (!display_) {
        qCritical() << "No X11 Display available";
        return;
    }
    root_ = DefaultRootWindow(display_);
    Bool supported = False;
    XkbSetDetectableAutoRepeat(display_, True, &supported);
    if (!supported) {
        qWarning() << "XkbSetDetectableAutoRepeat not supported — held chord may oscillate";
    }
    connect(qApp, &QCoreApplication::aboutToQuit, this, &HotkeyController::onAboutToQuit);
}

HotkeyController::~HotkeyController() { releaseAllGrabs(); }

bool HotkeyController::installGrabs() {
    if (!display_) return false;

    XSync(display_, False);
    g_xErrorCount = 0;
    g_prevHandler = XSetErrorHandler(xErrorTrap);

    for (unsigned int lock : kLockVariants) {
        XGrabKey(display_, AppConfig::tabKeycode, Mod4Mask | lock, root_,
                 False, GrabModeAsync, GrabModeAsync);
    }
    XSync(display_, False);
    XSetErrorHandler(g_prevHandler);

    if (g_xErrorCount > 0) {
        qCritical() << "XGrabKey failed (BadAccess); another client holds Super+Tab globally."
                    << "Check System Settings → Shortcuts.";
        // Release any partial grabs
        for (unsigned int lock : kLockVariants) {
            XUngrabKey(display_, AppConfig::tabKeycode, Mod4Mask | lock, root_);
        }
        XSync(display_, False);
        return false;
    }

    grabsInstalled_ = true;
    qApp->installNativeEventFilter(this);
    return true;
}

void HotkeyController::releaseAllGrabs() {
    if (!display_) return;
    if (keyboardGrabbed_) {
        XUngrabKeyboard(display_, CurrentTime);
        keyboardGrabbed_ = false;
    }
    if (grabsInstalled_) {
        for (unsigned int lock : kLockVariants) {
            XUngrabKey(display_, AppConfig::tabKeycode, Mod4Mask | lock, root_);
        }
        grabsInstalled_ = false;
    }
    XSync(display_, False);
}

void HotkeyController::onAboutToQuit() { releaseAllGrabs(); }

bool HotkeyController::nativeEventFilter(const QByteArray& eventType, void* message, long*) {
    if (eventType != "xcb_generic_event_t") return false;
    auto* ev = static_cast<xcb_generic_event_t*>(message);
    const uint8_t type = ev->response_type & ~0x80;

    if (type == XCB_KEY_PRESS) {
        auto* ke = reinterpret_cast<xcb_key_press_event_t*>(ev);
        if (ke->detail == AppConfig::tabKeycode && !keyboardGrabbed_
            && (ke->state & XCB_MOD_MASK_4)) {
            int rc = XGrabKeyboard(display_, root_, False,
                                   GrabModeAsync, GrabModeAsync, ke->time);
            if (rc != GrabSuccess) {
                qWarning() << "XGrabKeyboard failed rc=" << rc
                           << "— another X11 client holds a grab; abandoning this chord";
                return true;
            }
            keyboardGrabbed_ = true;
            emit chordPressed();
            return true;
        }
        if (ke->detail == AppConfig::tabKeycode && keyboardGrabbed_) {
            emit tabPressedAgain();
            return true;
        }
    }
    if (type == XCB_KEY_RELEASE) {
        auto* ke = reinterpret_cast<xcb_key_release_event_t*>(ev);
        if (ke->detail == AppConfig::tabKeycode && keyboardGrabbed_) {
            emit tabReleased();
            return true;
        }
        if (ke->detail == AppConfig::superKeycode && keyboardGrabbed_) {
            XUngrabKeyboard(display_, ke->time);
            keyboardGrabbed_ = false;
            emit allReleased();
            return true;
        }
    }
    return false;
}
