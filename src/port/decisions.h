/* decisions.h -- the player's choices, asked through one door (docs/decisions-plan.md).
 *
 * In the 1994 code a rule that needs the player's choice shows a popup and branches on what it
 * returns. Converted, the rule asks a question: the popup's call is written inside DECIDE, under
 * the question's id (questions.h) and what the question is about:
 *
 *     ans = DECIDE(Ask(Q_NATIVES_WELCOME).nation(nation).party(tribe_nation).unit(unit),
 *                  popi(LIT("INDIANWELCOME"), g_cur_tribe));
 *
 * With no answerer, decide() makes the original's call, there, once, and returns what it
 * returned: the Classic game is unchanged. An answerer (the rules tests, later a replay, another
 * player's seat, a different AI) may answer instead: the popup is then never built or shown, and
 * decide() leaves what the popup's end would have left (no speaker, no help, the text file
 * closed, the name or number typed). Every question is logged, however it was answered.
 *
 * What a question is about is read before the call, from values the rule already has: the
 * Ask's arguments must change nothing (no calls that draw, sound, roll or write). */
#ifndef PORT_DECISIONS_H
#define PORT_DECISIONS_H
#include <stdint.h>
#include "questions.h"

/* a question and its answer; C layout, read by the tests (tests/rules/game.py, Decision) */
struct Decision {
    int16_t question; /* Q_* */
    int16_t nation;   /* the nation asked (0-3), -1 for none */
    int16_t party;    /* the other side: a nation 0-3 or a tribe as a nation 4-11, -1 for none */
    int16_t unit;     /* the unit it is about, -1 for none */
    int16_t colony;   /* the colony it is about, -1 for none */
    int16_t goods;    /* the goods it is about, -1 for none */
    int32_t amount;   /* the money or quantity it names, 0 for none */
    int16_t answer;   /* what the original's call returned, or the answerer's answer */
    int16_t number;   /* DECIDE_NUMBER: the number typed */
    int16_t by;       /* DECIDED_BY_POPUP or DECIDED_BY_ANSWERER */
    int16_t turn;     /* the game's turn when it was asked */
    char text[32];    /* DECIDE_TEXT: the name typed */
};
enum {
    DECIDED_BY_POPUP,
    DECIDED_BY_ANSWERER,
};

/* what a question is about: Ask(Q_X).nation(n).party(p).unit(u).colony(c).goods(g).amount(a) */
struct Ask {
    Decision d;
    explicit Ask(int16_t question) : d()
    {
        d.question = question;
        d.nation = d.party = d.unit = d.colony = d.goods = -1;
    }
    Ask &nation(int16_t n)
    {
        d.nation = n;
        return *this;
    }
    Ask &party(int16_t n)
    {
        d.party = n;
        return *this;
    }
    Ask &unit(int16_t u)
    {
        d.unit = u;
        return *this;
    }
    Ask &colony(int16_t c)
    {
        d.colony = c;
        return *this;
    }
    Ask &goods(int16_t g)
    {
        d.goods = g;
        return *this;
    }
    Ask &amount(int32_t a)
    {
        d.amount = a;
        return *this;
    }
};

/* An answerer: returns 1 having set d->answer (and d->number or d->text for their kinds), or 0
 * to let the original's popup ask. One at a time; decision_answerer() returns the one before. */
typedef int (*DecisionAnswerer)(Decision *d);
DecisionAnswerer decision_answerer(DecisionAnswerer answerer);
/* A logger: sees every question once it is answered, however it was. */
typedef void (*DecisionLogger)(const Decision *d);
DecisionLogger decision_logger(DecisionLogger logger);

/* decide()'s two halves (decisions.cpp): the answerer's turn, the popup's end settled when it
 * answers; and the log, with the original's popup's answer and what it left */
bool decision_answered(Decision *d);
void decision_asked(Decision *d);
const char *question_name(int16_t question);

/* the rules tests' side (tests/rules/game.py): answer question q the next `times` times it is
 * asked (-1 always, 0 no more); forget every such answer; every question asked since the start,
 * and the last 4096 of them by index */
extern "C" {
void port_answer(int q, int answer, int number, const char *text, int times);
void port_answers_clear(void);
long port_decision_count(void);
int port_decision_get(long i, Decision *out);
}

template <class F> int16_t decide(Decision d, F &&original)
{
    if (decision_answered(&d))
        return d.answer;
    d.answer = original();
    decision_asked(&d);
    return d.answer;
}
#define DECIDE(ask, call) decide((ask).d, [&]() -> int16_t { return call; })
#endif
