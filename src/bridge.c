#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <dbus/dbus.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

static Display *display;
static KeyCode f9_key;
static int f9_down;
static volatile sig_atomic_t running = 1;
static int input_fd = -1;
static int output_fd = -1;
static time_t next_filter_attempt;
static int f5_logged;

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

static void close_filter(void) {
  if (output_fd >= 0) {
    (void)ioctl(output_fd, UI_DEV_DESTROY);
    close(output_fd);
    output_fd = -1;
  }
  if (input_fd >= 0) {
    (void)ioctl(input_fd, EVIOCGRAB, 0);
    close(input_fd);
    input_fd = -1;
  }
  f5_logged = 0;
}

static int open_uinput(const struct input_id *id) {
  int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
  if (fd < 0)
    return -1;

  if (ioctl(fd, UI_SET_EVBIT, EV_SYN) < 0 ||
      ioctl(fd, UI_SET_EVBIT, EV_KEY) < 0 ||
      ioctl(fd, UI_SET_EVBIT, EV_MSC) < 0 ||
      ioctl(fd, UI_SET_EVBIT, EV_REP) < 0)
    goto fail;
  for (int code = 0; code <= KEY_MAX; ++code) {
    if (code != KEY_F5 && ioctl(fd, UI_SET_KEYBIT, code) < 0)
      goto fail;
  }

  struct uinput_setup setup = {0};
  snprintf(setup.name, sizeof(setup.name), "Xiaomi Remote (F5 suppressed)");
  setup.id = *id;
  if (ioctl(fd, UI_DEV_SETUP, &setup) < 0 || ioctl(fd, UI_DEV_CREATE) < 0)
    goto fail;
  return fd;

fail:
  close(fd);
  return -1;
}

static void open_filter(void) {
  const char *address = getenv("XIAOMI_REMOTE_ADDRESS");
  if (!address || !*address)
    return;

  for (int number = 0; number < 64; ++number) {
    char path[64];
    snprintf(path, sizeof(path), "/dev/input/event%d", number);
    int fd = open(path, O_RDWR | O_NONBLOCK);
    if (fd < 0)
      continue;

    char unique[64] = {0};
    if (ioctl(fd, EVIOCGUNIQ(sizeof(unique) - 1), unique) >= 0 &&
        strcasecmp(unique, address) == 0) {
      struct input_id id;
      if (ioctl(fd, EVIOCGID, &id) < 0) {
        close(fd);
        return;
      }
      int virtual_fd = open_uinput(&id);
      if (virtual_fd < 0) {
        close(fd);
        return;
      }
      if (ioctl(fd, EVIOCGRAB, 1) < 0) {
        close(virtual_fd);
        close(fd);
        return;
      }
      input_fd = fd;
      output_fd = virtual_fd;
      fprintf(stderr, "vocotype-xiaomi-bridge: filtering F5 from %s\n", path);
      return;
    }
    close(fd);
  }
}

static void filter_events(void) {
  if (input_fd < 0)
    return;
  struct input_event events[32];
  for (;;) {
    ssize_t size = read(input_fd, events, sizeof(events));
    if (size <= 0) {
      if (size == 0 || (errno != EAGAIN && errno != EINTR))
        close_filter();
      return;
    }
    size_t count = (size_t)size / sizeof(events[0]);
    for (size_t index = 0; index < count; ++index) {
      if (events[index].type == EV_KEY && events[index].code == KEY_F5) {
        if (!f5_logged) {
          fprintf(stderr, "vocotype-xiaomi-bridge: suppressing remote F5\n");
          f5_logged = 1;
        }
        continue;
      }
      ssize_t written = write(output_fd, &events[index], sizeof(events[index]));
      if (written < 0 && errno != EAGAIN && errno != EINTR) {
        close_filter();
        return;
      }
    }
  }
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
    time_t now = time(NULL);
    if (input_fd < 0 && now >= next_filter_attempt) {
      open_filter();
      next_filter_attempt = now + 2;
    }
    filter_events();
    dbus_connection_read_write(connection, 5);
    DBusMessage *message;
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
  close_filter();
  dbus_connection_unref(connection);
  XCloseDisplay(display);
  return 0;
}
