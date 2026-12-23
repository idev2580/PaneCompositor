// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_scene.h>

// Loaded only in the single-output headless test. Observe destroy at the
// same point as a layer surface created after the output.
static struct wlr_scene *scene;
static struct wl_listener destroy;
static unsigned failures;

static void check_detached(struct wl_listener *listener, void *output) {
	wl_list_remove(&listener->link);
	if (wlr_scene_get_scene_output(scene, output)) {
		fprintf(stderr, "Scene output still active during layer cleanup\n");
		abort();
	}
	fprintf(stderr, "Scene output detached before layer cleanup\n");
}

bool wlr_scene_output_commit(struct wlr_scene_output *output,
		const struct wlr_scene_output_state_options *options) {
	if (!scene) {
		scene = output->scene;
		destroy.notify = check_detached;
		wl_signal_add(&output->output->events.destroy, &destroy);
	}
	if (failures < 3) {
		++failures;
		return false;
	}
	typeof(&wlr_scene_output_commit) commit = dlsym(RTLD_NEXT, "wlr_scene_output_commit");
	if (!commit) abort();
	return commit(output, options);
}
