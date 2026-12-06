/* decisions.cpp -- the player's choices, asked through one door (decisions.h,
 * docs/decisions-plan.md): the answerer's turn, what a popup that was not shown would have left,
 * the log, and the tests' answers. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <string.h>
#include <deque>
#include "port.h"
#include "decisions.h"
#include "debug_env.h"
#include "data/data.h"

namespace {
struct QuestionInfo {
    const char *name;
    int16_t number;
    DecideKind kind;
};
const QuestionInfo s_questions[] = {
#define QUESTION_INFO(name, number, kind) {#name, number, kind},
    QUESTIONS(QUESTION_INFO)
#undef QUESTION_INFO
};

const QuestionInfo *info(int16_t question)
{
    for (const QuestionInfo &q : s_questions)
        if (q.number == question)
            return &q;
    return nullptr;
}

DecisionAnswerer s_answerer;
DecisionLogger s_logger;

/* the tests' answers (port_answer): per question, the answer and how many times more to give it
 * (-1 always) */
struct Fixed {
    int times;
    int16_t answer, number;
    char text[32];
};
Fixed s_fixed[Q_COUNT];

/* the questions asked, the last ones, for the tests (port_decision_get) */
const size_t LOG_KEEP = 4096;
std::deque<Decision> s_log;
long s_logged; /* every question asked since the start */

FILE *s_file; /* OPENCOL_DECISIONS */
bool s_file_tried;

void log_decision(const Decision *d)
{
    if (s_log.size() == LOG_KEEP)
        s_log.pop_front();
    s_log.push_back(*d);
    s_logged++;
    if (!s_file_tried) {
        s_file_tried = true;
        const char *path = debug_env(ENV_OPENCOL_DECISIONS);
        if (path && *path)
            s_file = strcmp(path, "-") == 0 ? stderr : fopen(path, "w");
    }
    if (s_file) {
        fprintf(s_file, "turn %d %s nation %d party %d unit %d colony %d goods %d amount %ld: %d", d->turn,
                question_name(d->question), d->nation, d->party, d->unit, d->colony, d->goods,
                (long)d->amount, d->answer);
        const QuestionInfo *q = info(d->question);
        if (q && q->kind == DECIDE_NUMBER)
            fprintf(s_file, " number %d", d->number);
        if (q && q->kind == DECIDE_TEXT)
            fprintf(s_file, " text \"%s\"", d->text);
        fprintf(s_file, " (%s)\n", d->by == DECIDED_BY_ANSWERER ? "answerer" : "popup");
        fflush(s_file);
    }
    if (s_logger)
        s_logger(d);
}

int fixed_answer(Decision *d)
{
    if (d->question <= 0 || d->question >= Q_COUNT)
        return 0;
    Fixed &f = s_fixed[d->question];
    if (f.times == 0)
        return 0;
    if (f.times > 0)
        f.times--;
    d->answer = f.answer;
    d->number = f.number;
    memcpy(d->text, f.text, sizeof d->text);
    return 1;
}

/* What the popup's end would have left (Popup_exec, popup_exec_end), had it been shown: the next
 * popup starts with no speaker and no help, the text file the popup was built from is closed,
 * and the name or number typed is where the game reads it. The screen is untouched: the popup
 * would have restored what was under it. */
void popup_not_shown(const Decision *d)
{
    g_popup_nation = g_popup_dude = g_popup_tribe = -1;
    g_popup_help = g_popup_over_europe = 0;
    g_dialog_help_used = 0;
    text_close();
    const QuestionInfo *q = info(d->question);
    if (q && q->kind == DECIDE_TEXT) {
        memset(g_popup_input, 0, sizeof g_popup_input);
        memcpy(g_popup_input, d->text, strnlen(d->text, sizeof d->text - 1));
    }
    if (q && q->kind == DECIDE_NUMBER) {
        g_popup_number = d->number;
        snprintf(g_popup_input, sizeof g_popup_input, "%d", d->number);
    }
}
} // namespace

const char *question_name(int16_t question)
{
    const QuestionInfo *q = info(question);
    return q ? q->name : "Q_MESSAGE";
}

DecisionAnswerer decision_answerer(DecisionAnswerer answerer)
{
    DecisionAnswerer was = s_answerer;
    s_answerer = answerer;
    return was;
}

DecisionLogger decision_logger(DecisionLogger logger)
{
    DecisionLogger was = s_logger;
    s_logger = logger;
    return was;
}

bool decision_answered(Decision *d)
{
    if (d->question == Q_MESSAGE)
        return false;
    d->turn = g_game.turn_counter;
    if (!(s_answerer && s_answerer(d)) && !fixed_answer(d))
        return false;
    d->by = DECIDED_BY_ANSWERER;
    popup_not_shown(d);
    log_decision(d);
    return true;
}

void decision_asked(Decision *d)
{
    if (d->question == Q_MESSAGE)
        return;
    d->by = DECIDED_BY_POPUP;
    const QuestionInfo *q = info(d->question);
    if (q && q->kind == DECIDE_TEXT) {
        memset(d->text, 0, sizeof d->text);
        memcpy(d->text, g_popup_input, strnlen(g_popup_input, sizeof d->text - 1));
    }
    if (q && q->kind == DECIDE_NUMBER)
        d->number = g_popup_number;
    log_decision(d);
}

/* ---------------------------------------------------------------- the tests' side (game.py) */

/* answer question q with answer (number, text for their kinds) the next `times` times it is
 * asked, -1 always, 0 no more: the popup asks again */
extern "C" void port_answer(int q, int answer, int number, const char *text, int times)
{
    if (q <= 0 || q >= Q_COUNT)
        return;
    Fixed &f = s_fixed[q];
    f.times = times;
    f.answer = (int16_t)answer;
    f.number = (int16_t)number;
    memset(f.text, 0, sizeof f.text);
    if (text)
        memcpy(f.text, text, strnlen(text, sizeof f.text - 1));
}

extern "C" void port_answers_clear(void)
{
    memset(s_fixed, 0, sizeof s_fixed);
}

/* every question asked since the start; port_decision_get(i) for the last 4096 of them */
extern "C" long port_decision_count(void)
{
    return s_logged;
}

extern "C" int port_decision_get(long i, Decision *out)
{
    long first = s_logged - (long)s_log.size();
    if (i < first || i >= s_logged)
        return 0;
    *out = s_log[(size_t)(i - first)];
    return 1;
}
