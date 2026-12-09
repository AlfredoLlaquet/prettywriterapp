#include "draft.h"
#include "storage-platform.h"
#include <errno.h>
#include <glib/gstdio.h>
#include <string.h>

static gchar *
draft_directory(void)
{
    return g_build_filename(g_get_user_data_dir(), "prettywriter", "drafts", NULL);
}

gboolean
cw_draft_prepare(gchar **path, GError **error)
{
    g_autofree gchar *dir = draft_directory();
    if (g_mkdir_with_parents(dir, 0700) < 0) {
        g_set_error(error, G_FILE_ERROR, g_file_error_from_errno(errno),
                    "Cannot create the draft directory: %s", g_strerror(errno));
        return FALSE;
    }
    if (*path == NULL) {
        g_autofree gchar *id = g_uuid_string_random();
        g_autofree gchar *name = g_strconcat(id, ".txt", NULL);
        *path = g_build_filename(dir, name, NULL);
    }
    return TRUE;
}

gboolean
cw_draft_write_guarded(gchar **path, const gchar *text, CwWriteGate *gate, GError **error)
{
    if (!cw_disk_may_write(gate, FALSE, error) || !cw_draft_prepare(path, error))
        return FALSE;
    while (g_str_has_prefix(text, "\357\273\277"))
        text += 3;

    CwTargetStamp stamp;
    CwDiskSnapshot disk = { 0 };
    if (!cw_file_stamp_target(*path, &stamp, error) ||
        (stamp.exists && !cw_disk_read(*path, &stamp, &disk, error))) return FALSE;
    CwFileIdentity next;
    gboolean ok = cw_disk_write(*path, &disk, text, strlen(text), TRUE, gate, &next, error);
    g_free(disk.bytes);
    return ok;
}

void
cw_draft_remove(gchar **path)
{
    if (*path && g_unlink(*path) < 0 && errno != ENOENT)
        g_warning("Could not remove saved draft %s: %s", *path, g_strerror(errno));
    g_clear_pointer(path, g_free);
}

GPtrArray *
cw_draft_list(void)
{
    GPtrArray *paths = g_ptr_array_new_with_free_func(g_free);
    g_autofree gchar *dir = draft_directory();
    g_autoptr(GDir) entries = g_dir_open(dir, 0, NULL);
    const gchar *name;
    while (entries && (name = g_dir_read_name(entries))) {
        const gchar *suffix = strchr(name, '.');
        if (!suffix || !g_str_equal(suffix, ".txt"))
            continue;
        g_autofree gchar *id = g_strndup(name, suffix - name);
        if (!g_uuid_string_is_valid(id))
            continue;
        g_autofree gchar *path = g_build_filename(dir, name, NULL);
        if (g_file_test(path, G_FILE_TEST_IS_REGULAR))
            g_ptr_array_add(paths, g_steal_pointer(&path));
    }
    return paths;
}
