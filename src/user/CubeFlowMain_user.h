/**
 * USER-OWNED FILE - GENERATED ONCE BY HONEYGUI AUTOGEN.
 * This file is not overwritten after creation; edit it freely.
 */
#ifndef CUBEFLOWMAIN_USER_H
#define CUBEFLOWMAIN_USER_H

#include "../callbacks/CubeFlowMain_callbacks.h"
#include "../ui/CubeFlowMain_ui.h"

/* Lifecycle hook bound from HML (switchInFunctionName). */
void cubeflow_show(gui_view_t *view);

/* Face buttons: U R F D L B. */
void cubeflow_u(void *obj, gui_event_t *e);
void cubeflow_r(void *obj, gui_event_t *e);
void cubeflow_f(void *obj, gui_event_t *e);
void cubeflow_d(void *obj, gui_event_t *e);
void cubeflow_l(void *obj, gui_event_t *e);
void cubeflow_b(void *obj, gui_event_t *e);

/* Middle slices: M (between L/R), E (between U/D), S (between F/B). */
void cubeflow_m(void *obj, gui_event_t *e);
void cubeflow_e(void *obj, gui_event_t *e);
void cubeflow_s(void *obj, gui_event_t *e);

/* Operation buttons. */
void cubeflow_dir(void *obj, gui_event_t *e);
void cubeflow_scramble(void *obj, gui_event_t *e);
void cubeflow_reset(void *obj, gui_event_t *e);

#endif /* CUBEFLOWMAIN_USER_H */
