// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/KeymapBuilder.hpp"
#include "pane/MainColor.hpp"
#include "pane/OskPolicy.hpp"
#include "pane/SignalListener.hpp"
#include "pane/SessionOutput.hpp"
#include "pane/TouchMapping.hpp"
#include "pane/TouchPointTracker.hpp"
#include "pane/TouchPressRing.hpp"

#include <cstdint>
#include <list>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <sys/types.h>

struct wlr_box;
struct wl_client;
struct wl_display;
struct wl_global;
struct wl_event_loop;
struct wl_event_source;
struct wlr_data_control_manager_v1;
struct wlr_ext_data_control_manager_v1;
struct wlr_ext_foreign_toplevel_list_v1;
struct wlr_ext_image_copy_capture_manager_v1;
struct wlr_ext_output_image_capture_source_manager_v1;
struct wlr_foreign_toplevel_manager_v1;
struct wlr_allocator;
struct wlr_backend;
struct wlr_compositor;
struct wlr_data_device_manager;
struct wlr_input_device;
struct wlr_keyboard;
struct wlr_layer_shell_v1;
struct wlr_layer_surface_v1;
struct wlr_output;
struct wlr_output_layout;
struct wlr_renderer;
struct wlr_scene;
struct wlr_scene_output_layout;
struct wlr_scene_tree;
struct wlr_screencopy_manager_v1;
struct wlr_seat;
struct wlr_seat_client;
struct wlr_session;
struct wlr_subcompositor;
struct wlr_surface;
struct wlr_viewporter;
struct wlr_xdg_shell;
struct wlr_xdg_toplevel;
struct wlr_xdg_output_manager_v1;
struct xkb_keymap;

namespace pane {

class Cursor;
struct DisplayConfig;
class DisplayDbus;
class EisServer;
class InputDbus;
class InputManager;
class InputMethodProcess;
class InputMethodRelay;
class Keyboard;
class FallbackKeyboard;
class LockscreenProcess;
class OskProcess;
class ScreenOffLock;
class SessionLock;
class SleepLock;
class TestInput;
class LayerSurface;
class LauncherCapture;
class Output;
class Pointer;
class Popup;
class Shortcuts;
class SettingsDaemonProcess;
class PolkitAgentProcess;
class PortalProcess;
class ScreencopyAccess;
class SecurityContext;
class PowerDbus;
class PowerManager;
class Switch;
class ShellProcess;
class ToplevelCapture;
class View;
class VirtualPointerManager;
class Touch;
class XwaylandManager;
class TouchMapper;

class Server final {
public:
	static std::unique_ptr<Server> create();
	~Server();

	Server(const Server&) = delete;
	Server& operator=(const Server&) = delete;

	bool run();
	[[nodiscard]] bool isShellProcess(pid_t pid) const noexcept;
	void terminate() noexcept;

	[[nodiscard]] wl_display* display() const noexcept { return display_; }
	[[nodiscard]] wl_event_loop* eventLoop() const noexcept { return eventLoop_; }
	[[nodiscard]] wlr_allocator* allocator() const noexcept { return allocator_; }
	[[nodiscard]] wlr_renderer* renderer() const noexcept { return renderer_; }
	[[nodiscard]] wlr_output_layout* outputLayout() const noexcept {
		return outputLayout_;
	}
	[[nodiscard]] wlr_scene* scene() const noexcept { return scene_; }
	[[nodiscard]] wlr_scene_tree* viewTree() const noexcept { return viewTree_; }
	// X11 override-redirect windows (menus, tooltips): above the managed
	// windows, below the top layer.
	[[nodiscard]] wlr_scene_tree* unmanagedTree() const noexcept {
		return unmanagedTree_;
	}
	[[nodiscard]] wlr_compositor* compositor() const noexcept {
		return compositor_;
	}
	[[nodiscard]] wlr_xdg_output_manager_v1* xdgOutputManager() const noexcept {
		return xdgOutputManager_;
	}
	// Null when X11 applications are unavailable (no Xwayland).
	[[nodiscard]] XwaylandManager* xwayland() const noexcept {
		return xwayland_.get();
	}
	[[nodiscard]] bool xwaylandScaleApps() const noexcept;
	void setXwaylandScaleApps(bool scaleApps);
	void emitXwaylandScaleAppsChanged();
	// Surface pixels per layout pixel for input sent to `surface` (above 1
	// only for X11 windows when the X11 scale is above 1).
	[[nodiscard]] double surfaceInputScale(wlr_surface* surface) const noexcept;
	[[nodiscard]] wlr_scene_tree* layerTree(std::uint32_t layer) const noexcept;
	[[nodiscard]] wlr_scene_output_layout* sceneOutputLayout() const noexcept {
		return sceneOutputLayout_;
	}
	[[nodiscard]] wlr_seat* seat() const noexcept { return seat_; }
	[[nodiscard]] Cursor& cursor() const noexcept { return *cursor_; }
	[[nodiscard]] TouchMapper& touchMapper() const noexcept {
		return *touchMapper_;
	}
	[[nodiscard]] InputManager& inputManager() const noexcept {
		return *inputManager_;
	}
	[[nodiscard]] Shortcuts& shortcuts() const noexcept { return *shortcuts_; }
	[[nodiscard]] ScreencopyAccess& screencopyAccess() const noexcept {
		return *screencopyAccess_;
	}
	[[nodiscard]] PowerManager& powerManager() const noexcept {
		return *powerManager_;
	}
	[[nodiscard]] EisServer* eisServer() const noexcept {
		return eisServer_.get();
	}
	// True on a real seat (DRM/libinput through a wlroots session),
	// false for nested and headless backends.
	[[nodiscard]] bool hasSession() const noexcept { return session_; }
	[[nodiscard]] std::vector<Output*> outputList() const;
	void emitScreenOffChanged(bool off);
	// Cancels touch contacts and a touch-driven grab (screens going dark).
	void cancelTouchInput();
	// Sends the seat keyboard's current modifiers to the focused client
	// (they are not sent while the screens are dark).
	void resendKeyboardModifiers();
	[[nodiscard]] bool tapToClick() const;
	void setTapToClick(bool enabled);
	[[nodiscard]] const std::string& virtualKeyboard() const noexcept;
	bool setVirtualKeyboard(const std::string& desktopPath);
	[[nodiscard]] OskMode oskMode() const noexcept { return oskMode_; }
	void setOskMode(OskMode mode);
	[[nodiscard]] bool oskVisible() const noexcept { return oskVisible_; }
	[[nodiscard]] bool hasPhysicalKeyboard() const noexcept;
	void updateOskVisibility();
	[[nodiscard]] const KeymapBuilder::RemapMap& keyRemaps() const noexcept {
		return keyRemaps_;
	}
	bool setKeyRemaps(const KeymapBuilder::RemapMap& remaps);
	[[nodiscard]] xkb_keymap* buildKeyboardKeymap() const;
	void emitMediaKey(const std::string& action);
	[[nodiscard]] InputMethodRelay* inputMethodRelay() const noexcept {
		return inputMethodRelay_.get();
	}
	[[nodiscard]] wlr_keyboard* physicalKeyboard() const noexcept;
	// Main colour and dark/light scheme, used by the maximize preview.
	[[nodiscard]] MainColor mainColor() const noexcept { return mainColor_; }
	void setMainColor(MainColor color);
	[[nodiscard]] ColorScheme colorScheme() const noexcept { return colorScheme_; }
	void setColorScheme(ColorScheme scheme);

	wlr_foreign_toplevel_manager_v1* foreignToplevelManager() const { return foreignToplevelManager_; }
	wlr_ext_foreign_toplevel_list_v1* extForeignToplevelList() const noexcept {
		return extForeignToplevelList_;
	}
	[[nodiscard]] wlr_box placementArea(wlr_output* output = nullptr) const noexcept;
	void refreshViewLayouts();
	void updateSeatCapabilities() noexcept;
	void focusSurface(wlr_surface* surface);
	// A mapped top or overlay layer surface that asked for exclusive
	// keyboard interactivity, or nullptr. While one exists, keyboard focus
	// stays on it (wlr-layer-shell keyboard_interactivity "exclusive").
	[[nodiscard]] wlr_surface* exclusiveKeyboardSurface() const noexcept;
	void focusNext(View* current);
	// Clears keyboard focus without moving it to another window (unless a
	// lock screen or an exclusive-keyboard layer surface holds focus).
	void clearFocus();
	[[nodiscard]] View* viewForSurface(wlr_surface* surface) const noexcept;
	// Views in stacking order, topmost first.
	[[nodiscard]] std::vector<View*> stackedViews() const;
	// Moves one mapped view matching app_id (and title when non-empty) to
	// the center of its output. With several matches the focused one wins,
	// otherwise the first. Returns false when nothing matched.
	bool centerWindow(std::string_view appId, std::string_view title);
	[[nodiscard]] View* findViewById(std::uint64_t id) const noexcept;
	bool activateWindow(std::uint64_t id);
	bool moveResizeWindow(std::uint64_t id, int x, int y, int width,
		int height);
	bool closeWindow(std::uint64_t id);
	void emitWindowsChanged();
	// Asks the shell to toggle its launcher panel (Super key). The shell
	// subscribes to the compositor's ToggleLauncher signal.
	void toggleLauncher();
	// Switches to virtual terminal `vt` (1-based) through the wlroots
	// session (Ctrl+Alt+F<N>). Returns false when the compositor runs
	// without a session (nested/headless backend), so the key can be
	// delivered to clients instead.
	bool changeVt(unsigned vt);

	[[nodiscard]] std::vector<std::string> outputNames() const;
	[[nodiscard]] Output* findOutput(std::string_view name) noexcept;
	[[nodiscard]] const Output* findOutput(
		std::string_view name) const noexcept;
	bool applyOutput(std::string_view name, const DisplayConfig& config);
	[[nodiscard]] const std::string& primaryOutputName() const noexcept {
		return primaryOutputName_;
	}
	bool setPrimaryOutput(std::string_view name);
	[[nodiscard]] std::vector<TouchDeviceInfo> touchDevices() const;
	[[nodiscard]] std::vector<std::string> outputTouch(
		std::string_view name) const;
	void setOutputTouch(
		std::string_view name, std::vector<std::string> touches);
	void emitOutputsChanged();
	void emitOutputChanged(const std::string& name);
	void emitTouchDevicesChanged();
	void emitTapToClickChanged();
	void emitVirtualKeyboardChanged();
	// org.pane.Compositor.Shortcuts signals (docs/design/Shortcuts.md).
	void emitShortcutCaptured(const std::string& key);
	void emitShortcutsChanged();

	void removeOutput(Output& output);
	void addView(std::unique_ptr<View> view);
	void removeView(View& view);
	void removePopup(Popup& popup);
	void removePointer(Pointer& pointer);
	void removeTouch(Touch& touch);
	std::int32_t allocateTouchId() noexcept;
	// Remembers a touch-down so a later xdg move/resize request quoting
	// its serial can be recognized as touch-initiated and anchored at
	// the finger instead of the stale cursor position.
	void rememberTouchPress(std::uint32_t serial, wlr_seat_client* client,
		std::int32_t seatId, double lx, double ly) noexcept;
	[[nodiscard]] bool touchPressOrigin(std::uint32_t serial,
		wlr_seat_client* client, double& lx, double& ly,
		std::int32_t& seatId) const noexcept;
	// Live finger positions backing touch grabs whose request quotes
	// no known serial (stale or synthesized): with exactly one finger
	// down and no pointer button held, the request must be finger-driven.
	void noteTouchPoint(std::int32_t seatId, wlr_seat_client* client,
		double lx, double ly) noexcept;
	void forgetTouchPoint(std::int32_t seatId) noexcept;
	[[nodiscard]] bool touchPointPosition(
		std::int32_t seatId, double& lx, double& ly) const noexcept;
	[[nodiscard]] bool soleTouchPoint(std::int32_t& seatId,
		wlr_seat_client*& client, double& lx, double& ly) const noexcept;
	void removeKeyboard(Keyboard& keyboard);
	void removeSwitch(Switch& device);
	// Sets up a keyboard, pointer or touch device (backend or test input).
	void addInputDevice(wlr_input_device* device);
	LauncherCapture* launcherCapture() const noexcept;
	void removeLayerSurface(LayerSurface& surface);

	// Session lock (docs/design/LockScreen.md). lockSession() blanks every
	// output at once and starts pane-lockscreen; only pane-lockscreen can
	// unlock. While locked, only lock surfaces get input and only the VT
	// switch keys work.
	void takeScreenshot();
	void lockSession();
	[[nodiscard]] bool sessionLocked() const noexcept;
	// True once the lock covers every switched-on output.
	[[nodiscard]] bool lockShown() const noexcept;
	[[nodiscard]] wl_client* lockscreenClient() const noexcept;
	void lockscreenExited();
	// pane-lockscreen attached its lock object, lost it while still
	// running, or showed a lock surface.
	void lockscreenAttached();
	void lockscreenDetached();
	void lockscreenWorking();
	// The lock screen unlocked the session.
	void sessionUnlocked();
	void emitLockedChanged();
	void emitLockShown();
	void restoreFocusAfterUnlock(wlr_surface* previous);
	void lockAfterScreenOff(bool& enabled, std::uint32_t& delaySeconds) const;
	void setLockAfterScreenOff(bool enabled, std::uint32_t delaySeconds);
	// Call when every screen was switched off or back on (power button,
	// automatic screen off). Locks after the configured delay.
	void screenOffChanged(bool off);
	// Asks systemd-logind to suspend on a real seat session (no-op on
	// nested/headless backends so testing never suspends the host).
	bool suspendSystem();
	// Outputs currently in the output layout.
	[[nodiscard]] std::vector<wlr_output*> layoutOutputs() const;
	void scheduleFrames();
	void outputFramed(wlr_output* output);
	// Cancels every touch contact (sends wl_touch.cancel to its client).
	void cancelAllTouches();

private:
	Server() noexcept;
	bool initialize();
	bool createProtocolGlobals();

	// The display's only global filter (wl_display_set_global_filter).
	static bool filterGlobal(const wl_client* client, const wl_global* global,
		void* data);
	static void handleOutputLayoutChange(wl_listener* listener, void* data);
	static void saveSessionOutputs(wl_listener* listener, void* data);
	static void handleSessionActive(wl_listener* listener, void* data);
	static void handleNewOutput(wl_listener* listener, void* data);
	static void handleNewInput(wl_listener* listener, void* data);
	static void handleNewPopup(wl_listener* listener, void* data);
	static void handleNewToplevel(wl_listener* listener, void* data);
	static void handleNewLayerSurface(wl_listener* listener, void* data);
	void syncActiveView();
	static void handleKeyboardFocusChange(wl_listener* listener, void* data);
	static void handleRequestSelection(wl_listener* listener, void* data);
	static int handleTerminateSignal(int signalNumber, void* data);

	wl_display* display_{};
	wl_event_loop* eventLoop_{};
	wl_event_source* sigintSource_{};
	wl_event_source* sigtermSource_{};
	wlr_backend* backend_{};
	// Owned by the backend; null for nested/headless backends.
	wlr_session* session_{};
	wlr_renderer* renderer_{};
	wlr_allocator* allocator_{};

	wlr_compositor* compositor_{};
	wlr_subcompositor* subcompositor_{};
	// wp_viewporter: Firefox scales its content surface with a viewport
	// destination instead of wl_surface.set_buffer_scale. Without it Firefox
	// shows its buffer unscaled, larger than the window it takes input in.
	wlr_viewporter* viewporter_{};
	wlr_data_device_manager* dataDeviceManager_{};
	wlr_xdg_shell* xdgShell_{};
	wlr_layer_shell_v1* layerShell_{};
	wlr_xdg_output_manager_v1* xdgOutputManager_{};
	wlr_screencopy_manager_v1* screencopyManager_{};
	wlr_ext_image_copy_capture_manager_v1* extImageCopyCaptureManager_{};
	wlr_ext_output_image_capture_source_manager_v1*
		extOutputCaptureSourceManager_{};
	wlr_ext_foreign_toplevel_list_v1* extForeignToplevelList_{};
	wlr_ext_data_control_manager_v1* extDataControlManager_{};
	wlr_data_control_manager_v1* wlrDataControlManager_{};
	wlr_output_layout* outputLayout_{};
	wlr_scene* scene_{};
	wlr_scene_tree* backgroundLayer_{};
	wlr_scene_tree* bottomLayer_{};
	wlr_scene_tree* viewTree_{};
	wlr_scene_tree* unmanagedTree_{};
	wlr_scene_tree* topLayer_{};
	wlr_scene_tree* overlayLayer_{};
	wlr_scene_output_layout* sceneOutputLayout_{};
	wlr_seat* seat_{};
	std::unique_ptr<FallbackKeyboard> fallbackKeyboard_;
	wlr_foreign_toplevel_manager_v1* foreignToplevelManager_{};
	// Destroyed after the display, so its global filter stays valid
	// while the display destroys clients and globals.
	std::unique_ptr<SecurityContext> securityContext_;
	std::unique_ptr<ScreencopyAccess> screencopyAccess_;
	std::unique_ptr<ToplevelCapture> toplevelCapture_;
	std::unique_ptr<VirtualPointerManager> virtualPointerManager_;
	std::unique_ptr<EisServer> eisServer_;
	std::unique_ptr<Cursor> cursor_;
	std::unique_ptr<TouchMapper> touchMapper_;
	std::unique_ptr<InputManager> inputManager_;
	std::unique_ptr<Shortcuts> shortcuts_;
	std::unique_ptr<PowerManager> powerManager_;
	std::unique_ptr<PowerDbus> powerDbus_;
	std::unique_ptr<ShellProcess> shellProcess_;
	std::unique_ptr<SettingsDaemonProcess> settingsDaemon_;
	std::unique_ptr<PolkitAgentProcess> polkitAgent_;
	std::unique_ptr<PortalProcess> portalProcess_;
	std::unique_ptr<DisplayDbus> displayDbus_;
	std::unique_ptr<InputDbus> inputDbus_;
	std::unique_ptr<XwaylandManager> xwayland_;
	// Wanted before Xwayland exists (settings daemon) or without it.
	bool xwaylandScaleApps_{};
	std::unique_ptr<SessionLock> sessionLock_;
	std::unique_ptr<LockscreenProcess> lockscreenProcess_;
	std::unique_ptr<ScreenOffLock> screenOffLock_;
	std::unique_ptr<SleepLock> sleepLock_;
	std::unique_ptr<TestInput> testInput_;
	std::unique_ptr<InputMethodRelay> inputMethodRelay_;
	std::unique_ptr<InputMethodProcess> inputMethodProcess_;
	std::unique_ptr<OskProcess> oskProcess_;
	OskMode oskMode_{OskMode::Auto};
	bool oskVisible_{false};
	KeymapBuilder::RemapMap keyRemaps_;
	std::string primaryOutputName_;
	MainColor mainColor_{MainColor::Purple};
	ColorScheme colorScheme_{ColorScheme::Dark};

	std::list<std::unique_ptr<Output>> outputs_;
	std::list<std::unique_ptr<View>> views_;
	std::list<std::unique_ptr<Popup>> popups_;
	std::list<std::unique_ptr<Pointer>> pointers_;
	std::list<std::unique_ptr<Touch>> touches_;
	std::uint32_t nextTouchId_{};
	TouchPressRing touchPresses_;
	TouchPointTracker touchPoints_;
	std::list<std::unique_ptr<Keyboard>> keyboards_;
	std::list<std::unique_ptr<Switch>> switches_;
	std::list<std::unique_ptr<LayerSurface>> layerSurfaces_;

	SignalListener outputLayoutChangeListener_;
	SignalListener newOutputListener_;
	SignalListener newInputListener_;
	SignalListener newToplevelListener_;
	SignalListener newPopupListener_;
	SignalListener newLayerSurfaceListener_;
	SignalListener keyboardFocusListener_;
	SignalListener requestSelectionListener_;
	std::vector<SessionOutput> sessionOutputs_;
	SignalListener saveSessionOutputsListener_;
	SignalListener sessionActiveListener_;
};

} // namespace pane
