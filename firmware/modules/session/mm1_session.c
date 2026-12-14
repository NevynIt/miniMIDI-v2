#include "mm1_session_instance.h"

void mm1_session_init(mm1_session *session, mm1_gate gate)
{
    *session = (mm1_session){
        .gate = gate,
        .committed = {.addr = {MM1_BASE, MM1_MAIN}},
    };
}

mm1_result mm1_session_edit(mm1_session *session, mm1_edit edit)
{
    mm1_result result = {
        .request_intent = edit.intent,
        .committed = session->committed,
    };

    if (edit.addr.node != MM1_BASE || edit.addr.route != MM1_MAIN) {
        result.code = MM1_BAD_ADDR;
    } else if (edit.intent == 0 || edit.intent < session->committed.intent) {
        result.code = MM1_BAD_INTENT;
    } else if (edit.intent == session->committed.intent) {
        /* Same address and intent. The current commit is the original
           result for this replay slot; rejection never replaces it. */
        const mm1_edit last = session->last_edit;
        result.code = edit.expected_rev == last.expected_rev &&
                      edit.enable == last.enable ? MM1_APPLIED : MM1_BAD_INTENT;
    } else if (edit.expected_rev != session->committed.rev) {
        result.code = MM1_CONFLICT;
    } else if (session->committed.rev == UINT32_MAX || !session->gate.apply ||
               !session->gate.apply(session->gate.ctx, edit.addr, edit.enable)) {
        result.code = MM1_GATE_REFUSED;
    } else {
        session->committed.intent = edit.intent;
        ++session->committed.rev;
        session->committed.enabled = edit.enable;
        session->last_edit = edit;
        result.code = MM1_APPLIED;
        result.committed = session->committed;
    }

    return result;
}

mm1_state mm1_session_read(const mm1_session *session)
{
    return session->committed;
}
