/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Xavier Roche */

/* Loads a shipped login backend as the app does, and checks its entry points.
   Usage: wkloadcheck LIB */

#include "htsbrowserlogin.h"

#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    void *lib;
    hts_browser_login_get_fn get;
    const hts_browser_login_api *api;
    char version[HTS_BL_VERSION_MAX];

    if (argc != 2) {
        fprintf(stderr, "usage: wkloadcheck LIB\n");
        return 2;
    }

    lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);

    if (lib == NULL) {
        fprintf(stderr, "wkloadcheck: %s\n", dlerror());
        return 1;
    }

    *(void **) &get = dlsym(lib, HTS_BROWSER_LOGIN_ENTRY);
    api = get != NULL ? get(HTS_BROWSER_LOGIN_ABI) : NULL;

    if (api == NULL || api->size < HTS_BL_API_SIZE_1 || api->abi != HTS_BROWSER_LOGIN_ABI || get(HTS_BROWSER_LOGIN_ABI + 1) != NULL) {
        fprintf(stderr, "wkloadcheck: %s serves no usable ABI %d table\n", argv[1], HTS_BROWSER_LOGIN_ABI);
        return 1;
    }

    /* A shipped backend must not carry the test table. */
    if (dlsym(lib, "hts_browser_login_get_test") != NULL) {
        fprintf(stderr, "wkloadcheck: %s exports the test entry point\n", argv[1]);
        return 1;
    }

    version[0] = '\0';
    printf("wkloadcheck: loaded %s, available %d, WebKit %s\n", argv[1], (int) api->available(version, sizeof(version)),
           version);
    return 0;
}
