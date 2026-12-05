#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <limits.h>

enum state { OFF, PREPARED, ACTIVE, STOPPING };
struct crtc { enum state state; unsigned fb_refs, vblank_refs, pending_fences; uint64_t seq; };
static bool add_u64(uint64_t a, uint64_t b, uint64_t *out) { if (UINT64_MAX-a < b) return false; *out=a+b; return true; }
static bool pin_fb(struct crtc *c) { if (c->fb_refs==UINT_MAX) return false; c->fb_refs++; return true; }
static bool commit(struct crtc *c, bool check_ok, bool prepare_ok, bool arm_ok) {
    if (!check_ok || c->state==STOPPING) return false;
    if (!prepare_ok) return false;
    if (!pin_fb(c)) return false;
    c->state=PREPARED; c->pending_fences++;
    if (!arm_ok) { c->pending_fences--; c->fb_refs--; c->state=OFF; return false; }
    c->state=ACTIVE; c->seq++; return true;
}
static void complete(struct crtc *c) { assert(c->pending_fences); c->pending_fences--; }
static bool vblank_get(struct crtc *c) { if (c->state!=ACTIVE || c->vblank_refs==UINT_MAX) return false; c->vblank_refs++; return true; }
static void vblank_put(struct crtc *c) { assert(c->vblank_refs); c->vblank_refs--; }
static bool stop(struct crtc *c) { if (c->pending_fences || c->vblank_refs) return false; c->state=STOPPING; if (c->fb_refs) c->fb_refs--; c->state=OFF; return true; }
int main(void) {
 struct crtc c={.state=OFF}; uint64_t end;
 assert(!commit(&c,false,true,true));
 assert(!commit(&c,true,false,true));
 assert(!commit(&c,true,true,false)); assert(c.fb_refs==0 && c.pending_fences==0 && c.state==OFF);
 assert(commit(&c,true,true,true)); assert(c.state==ACTIVE && c.fb_refs==1 && c.pending_fences==1 && c.seq==1);
 assert(!stop(&c)); complete(&c); assert(vblank_get(&c)); assert(!stop(&c)); vblank_put(&c);
 assert(stop(&c)); assert(c.state==OFF && c.fb_refs==0);
 assert(!add_u64(UINT64_MAX-2,4,&end)); assert(add_u64(40,2,&end) && end==42);
 assert(!vblank_get(&c));
 puts("DRM/KMS model: 12 assertions passed"); puts("SUMMARY: 0 failure(s)"); return 0;
}
