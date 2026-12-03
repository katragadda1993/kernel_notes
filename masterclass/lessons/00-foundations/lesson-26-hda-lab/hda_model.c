#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#define RING 8
#define BDL_MAX 256
struct ring { unsigned wp, rp, used; uint32_t v[RING]; };
static int push(struct ring *r, uint32_t v) { if (r->used == RING) return -1; r->v[r->wp]=v; r->wp=(r->wp+1)%RING; r->used++; return 0; }
static int pop(struct ring *r, uint32_t *v) { if (!r->used) return -1; *v=r->v[r->rp]; r->rp=(r->rp+1)%RING; r->used--; return 0; }
struct bdl { uint64_t addr; uint32_t len; };
static int valid_bdl(uint64_t table_base, const struct bdl *b, unsigned n, uint64_t mask) {
 if (!b || !n || n>BDL_MAX || (table_base&127) || table_base>mask) return 0;
 for (unsigned i=0;i<n;i++) if (!b[i].len || b[i].addr>mask || (uint64_t)b[i].len-1>mask-b[i].addr) return 0;
 return 1;
}
int main(void) {
 struct ring corb={0}; uint32_t x=0;
 for(unsigned i=0;i<RING;i++) assert(push(&corb,0x1000+i)==0);
 assert(push(&corb,0xdead)==-1); puts("PASS: CORB full ring rejects overwrite");
 for(unsigned i=0;i<RING;i++){assert(pop(&corb,&x)==0);assert(x==0x1000+i);}
 assert(pop(&corb,&x)==-1); puts("PASS: CORB producer/consumer wrap and drain");
 struct ring rirb={0}; assert(push(&rirb,0x1234)==0); assert(pop(&rirb,&x)==0&&x==0x1234); puts("PASS: RIRB response consumption");
 struct bdl b[2]={{0x1000,4096},{0x3000,4096}};
 assert(valid_bdl(0x800,b,2,0xffffffff)); puts("PASS: aligned BDL table base accepted");
 assert(!valid_bdl(0x840,b,2,0xffffffff)); puts("PASS: misaligned BDL table base rejected");
 b[1].addr=0xfffff000; b[1].len=8192; assert(!valid_bdl(0x800,b,2,0xffffffff)); puts("PASS: BDL buffer address-length overflow rejected");
 b[1].addr=0x3000; b[1].len=0; assert(!valid_bdl(0x800,b,2,0xffffffff)); puts("PASS: zero-length BDL entry rejected");
 b[1].len=4096; assert(valid_bdl(0x800,b,2,0xffffffff));
 puts("SUMMARY: 8 checks passed (educational model only)"); return 0;
}
