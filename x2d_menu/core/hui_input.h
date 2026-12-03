#ifndef HUI_INPUT_H
#define HUI_INPUT_H

#include "hui_state.h"

/*
 * Process a touch or physical A1 II button/dial event.
 * Returns true if the event was consumed by HUI (caller should swallow it
 * from Sony stock firmware); returns false when overlay is closed and event
 * should pass through untouched.
 */
bool hui_handle_event(hui_state_t *st, hui_event_t ev);

/* Programmatic navigation helpers (also useful for tests & screen dumps) */
void hui_open_setting_modal(hui_state_t *st, hui_setting_id_t id);
void hui_close_modal(hui_state_t *st);
void hui_switch_tab(hui_state_t *st, hui_tab_t tab);

#endif /* HUI_INPUT_H */
