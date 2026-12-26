/*
 * Waybar opens tray menus before the app has sent all items, and GTK never resizes
 * an open menu. So hide it until its size settles, and reopen it if it doesn't fit.
 */
#include <gtk/gtk.h>

#define STATE_KEY "menu-fix"
#define SETTLED_FRAMES 3
#define MAX_HIDDEN_FRAMES 60
#define REOPEN_DELAY_MS 30 // reopening sooner makes the compositor close it
#define MAX_REOPENS 3

const size_t wbcffi_version = 1;

// One per menu, freed together with it
typedef struct {
    GtkWidget *menu;
    GdkEvent *click;
    guint tick;
    guint reopen_source;
    int width;
    int height;
    int settled_frames;
    int hidden_frames;
    int reopens;
    gboolean reopening;
    gboolean destroyed;
} MenuState;

static void set_redundant(GtkWidget *separator, gboolean redundant) {
    GtkStyleContext *style = gtk_widget_get_style_context(separator);

    if (redundant) {
        gtk_style_context_add_class(style, "redundant");
    } else {
        gtk_style_context_remove_class(style, "redundant");
    }
}

// CSS can't find doubled or trailing separators, its sibling order isn't the visible one
static void mark_separators(GtkWidget *menu) {
    GtkWidget *pending = NULL;
    gboolean seen_item = FALSE;
    GList *items = gtk_container_get_children(GTK_CONTAINER(menu));

    for (GList *l = items; l != NULL; l = l->next) {
        GtkWidget *item = l->data;

        if (!gtk_widget_get_visible(item)) {
            continue;
        }

        if (GTK_IS_SEPARATOR_MENU_ITEM(item)) {
            set_redundant(item, TRUE);
            if (seen_item && pending == NULL) {
                pending = item;
            }
        } else {
            if (pending != NULL) {
                set_redundant(pending, FALSE);
                pending = NULL;
            }
            seen_item = TRUE;
        }
    }

    g_list_free(items);
}

static void cancel_reopen(MenuState *state) {
    if (state->reopen_source != 0) {
        g_source_remove(state->reopen_source);
        state->reopen_source = 0;
    }
}

// The tray icon that was clicked can disappear while its menu is open
static gboolean can_reopen(const MenuState *state) {
    return !state->destroyed && state->click != NULL && state->click->any.window != NULL &&
           !gdk_window_is_destroyed(state->click->any.window);
}

static gboolean open_again(gpointer data) {
    MenuState *state = data;
    GtkWidget *menu = state->menu;

    state->reopen_source = 0;
    if (!can_reopen(state) || gtk_widget_get_mapped(menu)) {
        return G_SOURCE_REMOVE;
    }

    // Keeps the menu, and with it the state, alive until we're done
    g_object_ref(menu);
    state->reopening = TRUE;
    gtk_menu_popup_at_pointer(GTK_MENU(menu), state->click);
    state->reopening = FALSE;
    g_object_unref(menu);

    return G_SOURCE_REMOVE;
}

static gboolean close_and_reopen(gpointer data) {
    MenuState *state = data;
    GtkWidget *menu = state->menu;

    state->reopen_source = 0;

    g_object_ref(menu);
    gtk_menu_popdown(GTK_MENU(menu));
    if (can_reopen(state)) {
        state->reopen_source = g_timeout_add(REOPEN_DELAY_MS, open_again, state);
    }
    g_object_unref(menu);

    return G_SOURCE_REMOVE;
}

static gboolean on_frame(GtkWidget *menu, GdkFrameClock *clock, gpointer data) {
    MenuState *state = data;
    int width = 0;
    int height = 0;

    // Never leave a menu that keeps changing invisible
    if (state->hidden_frames < MAX_HIDDEN_FRAMES) {
        state->hidden_frames++;
        if (state->hidden_frames == MAX_HIDDEN_FRAMES) {
            gtk_widget_set_opacity(menu, 1);
        }
    }

    gtk_widget_get_preferred_width(menu, NULL, &width);
    gtk_widget_get_preferred_height(menu, NULL, &height);

    if (width != state->width || height != state->height) {
        mark_separators(menu);
        state->width = width;
        state->height = height;
        state->settled_frames = 0;
        return G_SOURCE_CONTINUE;
    }

    if (state->settled_frames >= SETTLED_FRAMES) {
        return G_SOURCE_CONTINUE;
    }
    state->settled_frames++;
    if (state->settled_frames < SETTLED_FRAMES) {
        return G_SOURCE_CONTINUE;
    }

    gboolean fits = gtk_widget_get_allocated_width(menu) >= width &&
                    gtk_widget_get_allocated_height(menu) == height;

    if (fits || state->reopens >= MAX_REOPENS || !can_reopen(state)) {
        gtk_widget_set_opacity(menu, 1);
    } else if (state->reopen_source == 0) {
        state->reopens++;
        state->reopen_source = g_idle_add(close_and_reopen, state);
    }

    return G_SOURCE_CONTINUE;
}

static void on_unmap(GtkWidget *menu, gpointer data) {
    MenuState *state = data;

    cancel_reopen(state);

    // Left on a closed menu, it would keep waking waybar on every frame
    if (state->tick != 0) {
        gtk_widget_remove_tick_callback(menu, state->tick);
        state->tick = 0;
    }
}

static void on_destroy(GtkWidget *menu, gpointer data) {
    MenuState *state = data;

    state->destroyed = TRUE;
    cancel_reopen(state);
}

static void free_state(gpointer data) {
    MenuState *state = data;

    cancel_reopen(state);
    g_clear_pointer(&state->click, gdk_event_free);
    g_free(state);
}

static MenuState *get_state(GtkWidget *menu) {
    MenuState *state = g_object_get_data(G_OBJECT(menu), STATE_KEY);

    if (state == NULL) {
        state = g_new0(MenuState, 1);
        state->menu = menu;
        g_object_set_data_full(G_OBJECT(menu), STATE_KEY, state, free_state);
        g_signal_connect(menu, "unmap", G_CALLBACK(on_unmap), state);
        g_signal_connect(menu, "destroy", G_CALLBACK(on_destroy), state);
    }

    return state;
}

static gboolean is_submenu(GtkWidget *menu) {
    return GTK_IS_MENU_ITEM(gtk_menu_get_attach_widget(GTK_MENU(menu)));
}

static gboolean on_map(GSignalInvocationHint *hint, guint n_values, const GValue *values, gpointer data) {
    GtkWidget *menu = g_value_get_object(&values[0]);

    if (!GTK_IS_MENU(menu) || is_submenu(menu)) {
        return TRUE;
    }

    MenuState *state = get_state(menu);

    if (!state->reopening) {
        cancel_reopen(state);
        g_clear_pointer(&state->click, gdk_event_free);
        state->click = gtk_get_current_event();
        state->reopens = 0;
    }

    state->width = 0;
    state->height = 0;
    state->settled_frames = 0;
    state->hidden_frames = 0;
    if (state->tick == 0) {
        state->tick = gtk_widget_add_tick_callback(menu, on_frame, state, NULL);
    }
    gtk_widget_set_opacity(menu, 0);

    return TRUE;
}

static gboolean on_show(GSignalInvocationHint *hint, guint n_values, const GValue *values, gpointer data) {
    GtkWidget *menu = g_value_get_object(&values[0]);

    if (GTK_IS_MENU(menu)) {
        mark_separators(menu);
    }

    return TRUE;
}

void *wbcffi_init(const void *info, const void *config, size_t config_len) {
    // Hooks are shared by all bars and outlive config reloads (see nodelete in the Makefile)
    static gboolean hooked = FALSE;

    if (!hooked) {
        // The signals only exist once the widget class is loaded
        g_type_class_unref(g_type_class_ref(GTK_TYPE_MENU));
        g_signal_add_emission_hook(g_signal_lookup("show", GTK_TYPE_WIDGET), 0, on_show, NULL, NULL);
        g_signal_add_emission_hook(g_signal_lookup("map", GTK_TYPE_WIDGET), 0, on_map, NULL, NULL);
        hooked = TRUE;
    }

    return &hooked;
}

void wbcffi_deinit(void *instance) {
}
