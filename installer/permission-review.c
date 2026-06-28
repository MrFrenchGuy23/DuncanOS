#include "permission-review.h"
#include <string.h>
#include <stdio.h>

static const PermissionEntry permission_map[] = {
    {"network",     "Network",     "Access the internet",
     DUC_PERM_LOW},
    {"ipc",         "IPC",         "Communicate with other processes",
     DUC_PERM_MEDIUM},
    {"x11",         "X11 Display", "Access individual application windows",
     DUC_PERM_MEDIUM},
    {"wayland",     "Wayland",     "Access the display server",
     DUC_PERM_MEDIUM},
    {"pulseaudio",  "Audio",       "Play and record sound",
     DUC_PERM_MEDIUM},
    {"alsa",        "Audio",       "Play and record sound via ALSA",
     DUC_PERM_MEDIUM},
    {"microphone",  "Microphone",  "Access your microphone for voice input",
     DUC_PERM_HIGH},
    {"camera",      "Camera",      "Access your camera for video",
     DUC_PERM_HIGH},
    {"dri",         "GPU Access",  "Access hardware-accelerated graphics",
     DUC_PERM_LOW},
    {"home",        "Home Files",  "Read and write files in your home folder",
     DUC_PERM_HIGH},
    {"host",        "All Files",   "Read and write all files on your system",
     DUC_PERM_HIGH},
    {"xdg-download","Downloads",   "Access your Downloads folder",
     DUC_PERM_MEDIUM},
    {"xdg-documents","Documents",  "Access your Documents folder",
     DUC_PERM_MEDIUM},
    {"xdg-pictures","Pictures",    "Access your Pictures folder",
     DUC_PERM_MEDIUM},
    {"xdg-music",   "Music",       "Access your Music folder",
     DUC_PERM_MEDIUM},
    {"xdg-videos",  "Videos",      "Access your Videos folder",
     DUC_PERM_MEDIUM},
    {"xdg-config",  "Config",      "Access application configuration files",
     DUC_PERM_MEDIUM},
    {"xdg-data",    "App Data",    "Access application data files",
     DUC_PERM_MEDIUM},
    {"xdg-cache",   "Cache",       "Access application cache files",
     DUC_PERM_LOW},
    {"dbus",        "D-Bus",       "Communicate with system and session services",
     DUC_PERM_MEDIUM},
    {"notifications","Notifications","Send you notifications",
     DUC_PERM_LOW},
    {"printers",    "Printing",    "Access printer services",
     DUC_PERM_LOW},
    {"ssh-auth",    "SSH Agent",   "Access your SSH authentication agent",
     DUC_PERM_HIGH},
    {"input",       "Input Events","Read input from keyboards and mice",
     DUC_PERM_HIGH},
    {"bluetooth",   "Bluetooth",   "Access Bluetooth hardware",
     DUC_PERM_MEDIUM},
    {"cups",        "CUPS",        "Access the printing system",
     DUC_PERM_LOW},
    {"ldap",        "LDAP",        "Access LDAP directory services",
     DUC_PERM_MEDIUM},
    {"location",    "Location",    "Access location services",
     DUC_PERM_HIGH},
    {"pcsc",        "Smart Cards", "Access smart card readers",
     DUC_PERM_MEDIUM},
    {"gpg",         "GPG Agent",   "Access your GPG encryption keys",
     DUC_PERM_HIGH},
    {"system-dbus", "System Bus",  "Access system-wide D-Bus services",
     DUC_PERM_HIGH},
    {"session-dbus","Session Bus", "Communicate with session services",
     DUC_PERM_MEDIUM},
    {"shared-memory","Shared Memory","Access shared memory segments",
     DUC_PERM_MEDIUM},
    {"multiarch",   "Multiarch",   "Run applications for other architectures",
     DUC_PERM_LOW},
    {"devel",       "Development", "Access development tools and libraries",
     DUC_PERM_MEDIUM},
    {"documents",   "Documents",   "Access document files",
     DUC_PERM_MEDIUM},
    {"downloads",   "Downloads",   "Access downloaded files",
     DUC_PERM_MEDIUM},
    {"videos",      "Videos",      "Access video files",
     DUC_PERM_MEDIUM},
    {"music",       "Music",       "Access music files",
     DUC_PERM_MEDIUM},
    {"pictures",    "Pictures",    "Access picture files",
     DUC_PERM_MEDIUM},
    {"public",      "Public",      "Access the public shared folder",
     DUC_PERM_MEDIUM},
    {NULL, NULL, NULL, DUC_PERM_LOW}
};

const PermissionEntry *permission_lookup(const char *perm_id,
                                         const char *section)
{
    if (!perm_id || !*perm_id)
        return NULL;

    for (int i = 0; permission_map[i].id; i++) {
        if (g_ascii_strcasecmp(permission_map[i].id, perm_id) == 0)
            return &permission_map[i];
    }

    return NULL;
}

const char *permission_risk_color(DucPermissionRisk risk)
{
    switch (risk) {
    case DUC_PERM_HIGH:   return "\033[31m";
    case DUC_PERM_MEDIUM: return "\033[33m";
    case DUC_PERM_LOW:    return "\033[32m";
    default:              return "\033[0m";
    }
}

const char *permission_risk_label(DucPermissionRisk risk)
{
    switch (risk) {
    case DUC_PERM_HIGH:   return "\xf0\x9f\x94\xb4";
    case DUC_PERM_MEDIUM: return "\xf0\x9f\x9f\xa1";
    case DUC_PERM_LOW:    return "\xf0\x9f\x9f\xa2";
    default:              return "  ";
    }
}

void permission_print_list(const char * const *permissions, int width)
{
    if (!permissions || !*permissions) {
        printf("  No special permissions required\n");
        return;
    }

    int label_w = 0;
    for (int i = 0; permissions[i]; i++) {
        const char *perm = permissions[i];
        const char *section = NULL;
        const char *key = perm;

        char *colon = strchr(perm, ':');
        if (colon) {
            section = perm;
            key = colon + 1;
        }

        const PermissionEntry *entry = permission_lookup(key, section);
        int lw = (int)strlen(entry ? entry->label : key);
        if (lw > label_w) label_w = lw;
    }

    for (int i = 0; permissions[i]; i++) {
        const char *perm = permissions[i];
        const char *section = NULL;
        const char *key = perm;
        char *colon = strchr(perm, ':');

        if (colon) {
            section = perm;
            key = colon + 1;
        }

        const PermissionEntry *entry = permission_lookup(key, section);
        const char *label = entry ? entry->label : key;
        const char *explanation = entry ? entry->explanation : key;
        DucPermissionRisk risk = entry ? entry->risk : DUC_PERM_MEDIUM;

        printf("  %s%s  %-*s  %s\033[0m\n",
               permission_risk_color(risk),
               permission_risk_label(risk),
               label_w, label, explanation);
    }
}
