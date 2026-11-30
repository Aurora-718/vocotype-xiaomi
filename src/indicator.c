#include <libayatana-appindicator/app-indicator.h>
#include <dbus/dbus.h>
#include <glib-unix.h>
#include <gtk/gtk.h>
#include <stdio.h>

struct device {
  const char *label;
  const char *characteristic;
};

static struct device devices[] = {
    {"遥控器", NULL},
    {"鼠标", NULL},
};

static AppIndicator *indicator;
static GMainLoop *loop;
static DBusConnection *connection;

static int read_battery(const char *path) {
  int value = -1;
  DBusError error;
  DBusMessage *message;
  DBusMessage *reply;
  DBusMessageIter options;

  dbus_error_init(&error);
  message = dbus_message_new_method_call("org.bluez", path, "org.bluez.GattCharacteristic1", "ReadValue");
  if (!message)
    return -1;

  dbus_message_iter_init_append(message, &options);
  DBusMessageIter array;
  dbus_message_iter_open_container(&options, DBUS_TYPE_ARRAY, "{sv}", &array);
  dbus_message_iter_close_container(&options, &array);

  reply = dbus_connection_send_with_reply_and_block(connection, message, 1000, &error);
  dbus_message_unref(message);
  if (reply) {
    DBusMessageIter result;
    dbus_message_iter_init(reply, &result);
    if (dbus_message_iter_get_arg_type(&result) == DBUS_TYPE_ARRAY) {
      DBusMessageIter bytes;
      unsigned char battery;
      dbus_message_iter_recurse(&result, &bytes);
      if (dbus_message_iter_get_arg_type(&bytes) == DBUS_TYPE_BYTE) {
        dbus_message_iter_get_basic(&bytes, &battery);
        value = battery;
      }
    }
    dbus_message_unref(reply);
  }
  dbus_error_free(&error);
  return value;
}

static void refresh(void) {
  int remote = read_battery(devices[0].characteristic);
  int mouse = read_battery(devices[1].characteristic);
  char remote_text[16];
  char mouse_text[16];
  char label[96];

  snprintf(remote_text, sizeof(remote_text), remote < 0 ? "--" : "%d%%", remote);
  snprintf(mouse_text, sizeof(mouse_text), mouse < 0 ? "--" : "%d%%", mouse);
  snprintf(label, sizeof(label), "%s %s  %s %s", devices[0].label, remote_text,
           devices[1].label, mouse_text);
  app_indicator_set_label(indicator, label, "100%");
}

static gboolean refresh_timeout(gpointer data) {
  (void)data;
  refresh();
  return G_SOURCE_CONTINUE;
}

static gboolean microphone_service_active(void) {
  gint status = 0;
  if (!g_spawn_command_line_sync(
          "systemctl --user is-active --quiet xiaomi-system-microphone.service",
          NULL, NULL, &status, NULL))
    return FALSE;
  return status == 0;
}

static void toggle_microphone(GtkCheckMenuItem *item, gpointer data) {
  (void)data;
  gboolean enabled = gtk_check_menu_item_get_active(item);
  gint status = 0;
  const char *command = enabled
      ? "systemctl --user start xiaomi-system-microphone.service"
      : "systemctl --user stop xiaomi-system-microphone.service";
  if (!g_spawn_command_line_sync(command, NULL, NULL, &status, NULL) || status != 0)
    gtk_check_menu_item_set_active(item, !enabled);
}

static void quit(void) {
  if (loop)
    g_main_loop_quit(loop);
}

int main(int argc, char **argv) {
  (void)argv;
  DBusError error;

  devices[0].characteristic = getenv("XIAOMI_REMOTE_BATTERY_CHARACTERISTIC");
  devices[1].characteristic = getenv("XIAOMI_MOUSE_BATTERY_CHARACTERISTIC");
  if (!devices[0].characteristic || !devices[1].characteristic ||
      !*devices[0].characteristic || !*devices[1].characteristic) {
    fprintf(stderr, "xiaomi-battery-indicator: battery characteristics are not configured\n");
    return 1;
  }

  gtk_init(&argc, &argv);
  dbus_error_init(&error);
  connection = dbus_bus_get(DBUS_BUS_SYSTEM, &error);
  if (!connection) {
    fprintf(stderr, "xiaomi-battery-indicator: D-Bus failed: %s\n", error.message);
    dbus_error_free(&error);
    return 1;
  }
  dbus_connection_set_exit_on_disconnect(connection, FALSE);
  dbus_error_free(&error);

  indicator = app_indicator_new("xiaomi-battery", "battery", APP_INDICATOR_CATEGORY_HARDWARE);
  app_indicator_set_status(indicator, APP_INDICATOR_STATUS_ACTIVE);
  app_indicator_set_title(indicator, "小米设备电量");

  GtkWidget *menu = gtk_menu_new();
  GtkWidget *microphone_item = gtk_check_menu_item_new_with_label("系统麦克风（共享遥控器）");
  gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(microphone_item),
                                 microphone_service_active());
  g_signal_connect(microphone_item, "toggled", G_CALLBACK(toggle_microphone), NULL);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), microphone_item);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
  GtkWidget *refresh_item = gtk_menu_item_new_with_label("立即刷新");
  g_signal_connect(refresh_item, "activate", G_CALLBACK(refresh), NULL);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), refresh_item);
  GtkWidget *quit_item = gtk_menu_item_new_with_label("退出");
  g_signal_connect(quit_item, "activate", G_CALLBACK(quit), NULL);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), quit_item);
  gtk_widget_show_all(menu);
  app_indicator_set_menu(indicator, GTK_MENU(menu));

  refresh();
  g_timeout_add_seconds(60, refresh_timeout, NULL);
  g_unix_signal_add(SIGTERM, (GSourceFunc)quit, NULL);
  g_unix_signal_add(SIGINT, (GSourceFunc)quit, NULL);

  loop = g_main_loop_new(NULL, FALSE);
  g_main_loop_run(loop);
  g_main_loop_unref(loop);
  loop = NULL;
  dbus_connection_unref(connection);
  return 0;
}
