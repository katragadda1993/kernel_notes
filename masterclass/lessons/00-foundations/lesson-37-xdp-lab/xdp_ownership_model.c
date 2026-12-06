#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
enum action { PASS, DROP, TX, REDIRECT };
enum owner { DRIVER, STACK, XDP_TXQ, REDIRECT_TARGET, FREED };
struct frame { enum owner owner; unsigned generation; bool mapped; };
static bool transition(struct frame *f, enum action a, unsigned gen)
{
    if (!f->mapped || f->generation != gen || f->owner != DRIVER) return false;
    switch (a) { case PASS: f->owner=STACK; break; case DROP: f->owner=FREED; break; case TX: f->owner=XDP_TXQ; break; case REDIRECT: f->owner=REDIRECT_TARGET; break; }
    return true;
}
int main(void)
{
    struct frame f={DRIVER,7,true};
    assert(transition(&f,REDIRECT,7) && f.owner==REDIRECT_TARGET);
    assert(!transition(&f,DROP,7));
    f=(struct frame){DRIVER,7,true}; assert(transition(&f,PASS,7) && f.owner==STACK);
    f=(struct frame){DRIVER,7,true}; assert(transition(&f,TX,7) && f.owner==XDP_TXQ);
    f=(struct frame){DRIVER,6,true}; assert(!transition(&f,PASS,7));
    f=(struct frame){DRIVER,7,false}; assert(!transition(&f,REDIRECT,7));
    f=(struct frame){DRIVER,7,true}; assert(transition(&f,DROP,7) && f.owner==FREED);
    puts("PASS: 7 XDP ownership/generation assertions"); return 0;
}
