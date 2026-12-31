#include "gui_api.h"
#include "gui_view.h"
#include "gui_components_init.h"
#include "gui_vfs.h"

/* @protected start entry_includes */
// Add user includes here
/* @protected end entry_includes */

/* Resource pack check: version.txt holds the id computed while packing resources.
 * Missing or different id means the flashed resources do not match this firmware.
 * The message uses the font compiled into the firmware, never one from romfs. */
#include "gui_text.h"
#include "default_font.h"

#define APP_ROMFS_VERSION_PATH_ROOT "/version.txt"
#define APP_ROMFS_VERSION_ID_ROOT   "301c403b9c312239"

static int app_romfs_check(const char *path, const char *expect)
{
    char got[32] = {0};
    int len;
    gui_vfs_file_t *file = gui_vfs_open(path, GUI_VFS_READ);

    if (file != NULL)
    {
        len = gui_vfs_read(file, got, sizeof(got) - 1);
        gui_vfs_close(file);
        while (len > 0 && (got[len - 1] == '\n' || got[len - 1] == '\r' || got[len - 1] == ' '))
        {
            got[--len] = '\0';
        }
        if (strcmp(got, expect) == 0)
        {
            return 0;
        }
    }

    gui_text_t *text = gui_text_create(gui_obj_get_root(), "RomfsMismatchText",
                                       24, 160, 312, 32);
    gui_text_set(text, "ROMFS NOT MATCH", GUI_FONT_SRC_BMP, gui_rgb(255, 96, 96),
                 (uint16_t)(sizeof("ROMFS NOT MATCH") - 1), 24);
    gui_text_type_set(text, (void *)default_font_bitmap, FONT_SRC_MEMADDR);
    gui_text_mode_set(text, MULTI_LEFT);
    return -1;
}

static int app_init(void)
{
#ifdef _HONEYGUI_SIMULATOR_
    // Simulator: Mount POSIX filesystem
    gui_vfs_mount_posix("/", "./assets");
#else
    // SOC: Mount romfs from flash address
    gui_vfs_mount_romfs("/", (void *)0x704D1000, 0);
#endif
    if (app_romfs_check(APP_ROMFS_VERSION_PATH_ROOT, APP_ROMFS_VERSION_ID_ROOT) != 0)
    {
        return 0; /* error screen shown, do not create the main view */
    }

    /* @protected start app_init_pre */
    // Add user initialization code here (runs before the main view is created)
    /* @protected end app_init_pre */

    gui_view_create(gui_obj_get_root(), "CubeFlowMainView", 0, 0, 0, 0);

    /* @protected start app_init_post */
    // Add user initialization code here (runs after the main view is created)
    /* @protected end app_init_post */

    return 0;
}

GUI_INIT_APP_EXPORT(app_init);
