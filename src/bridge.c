#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <dbus/dbus.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static Display *display;
static KeyCode f9_key;
static int f9_down;
static volatile sig_atomic_t running = 1;

static void stop_running(int signal) {
  (void)signal;
  running = 0;
}

static void set_f9(int down) {
  if (!display || down == f9_down)
    return;
  XTestFakeKeyEvent(display, f9_key, down, CurrentTime);
  XFlush(display);
  f9_down = down;
  fprintf(stderr, "vocotype-xiaomi-bridge: F9 %s\n", down ? "down" : "up");
}

static void handle_state(const char *state) {
  if (strcmp(state, "streaming") == 0)
    set_f9(1);
  else if (strcmp(state, "connected") == 0) {
    if (f9_down)
      usleep(500000);
    set_f9(0);
  } else if (strcmp(state, "disconnected") == 0)
    set_f9(0);
}

int main(void) {
  const char *match = "type='signal',interface='org.atvvoice.Daemon',member='MicStateChanged',path='/org/atvvoice/Daemon'";
  DBusError error;
  DBusConnection *connection;

  signal(SIGINT, stop_running);
  signal(SIGTERM, stop_running);

  display = XOpenDisplay(NULL);
  if (!display) {
    fprintf(stderr, "vocotype-xiaomi-bridge: cannot open X display\n");
    return 1;
  }
  f9_key = XKeysymToKeycode(display, XStringToKeysym("F9"));

  dbus_error_init(&error);
  connection = dbus_bus_get(DBUS_BUS_SESSION, &error);
  if (!connection) {
    fprintf(stderr, "vocotype-xiaomi-bridge: D-Bus connection failed: %s\n", error.message);
    XCloseDisplay(display);
    dbus_error_free(&error);
    return 1;
  }

  dbus_bus_add_match(connection, match, &error);
  if (dbus_error_is_set(&error)) {
    fprintf(stderr, "vocotype-xiaomi-bridge: D-Bus match failed: %s\n", error.message);
    dbus_connection_unref(connection);
    XCloseDisplay(display);
    dbus_error_free(&error);
    return 1;
  }

  fprintf(stderr, "vocotype-xiaomi-bridge: listening for ATVVoice state\n");
  while (running) {
    DBusMessage *message;
    dbus_connection_read_write(connection, 100);
    while ((message = dbus_connection_pop_message(connection)) != NULL) {
      const char *state;
      if (dbus_message_is_signal(message, "org.atvvoice.Daemon", "MicStateChanged") &&
          dbus_message_get_args(message, &error, DBUS_TYPE_STRING, &state, DBUS_TYPE_INVALID)) {
        fprintf(stderr, "vocotype-xiaomi-bridge: state=%s\n", state);
        handle_state(state);
      }
      if (dbus_error_is_set(&error))
        dbus_error_free(&error);
      dbus_message_unref(message);
    }
  }

  set_f9(0);
  dbus_connection_unref(connection);
  XCloseDisplay(display);
  return 0;
}
