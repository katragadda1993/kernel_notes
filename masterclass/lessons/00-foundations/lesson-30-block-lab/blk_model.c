#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#define RING 4
#define MAX_SEGS 8
#define SECTOR 512u
struct seg { uint64_t addr; uint32_t len; };
struct bio { struct seg s[MAX_SEGS]; unsigned nr; uint64_t bytes; };
struct req { unsigned tag; uint64_t lba; uint32_t sectors; int write, fua, flush, in_flight, completed; };
struct queue { struct req *slots[RING]; unsigned head, tail, used; };
static int bio_add(struct bio *b,uint64_t a,uint32_t n){if(!n||b->nr==MAX_SEGS||UINT64_MAX-b->bytes<n)return -EINVAL;b->s[b->nr++]=(struct seg){a,n};b->bytes+=n;return 0;}
static int limits(const struct bio*b,uint32_t max,uint32_t segs,uint32_t align){if(!b->nr||b->nr>segs||b->bytes>max||b->bytes%SECTOR)return -EINVAL;for(unsigned i=0;i<b->nr;i++)if(b->s[i].addr%align)return -EINVAL;return 0;}
static int submit(struct queue*q,struct req*r){if(q->used==RING||r->in_flight||r->completed)return -EBUSY;q->slots[q->tail]=r;q->tail=(q->tail+1)%RING;q->used++;r->in_flight=1;return 0;}
static struct req*complete_one(struct queue*q){if(!q->used)return NULL;struct req*r=q->slots[q->head];q->slots[q->head]=NULL;q->head=(q->head+1)%RING;q->used--;r->in_flight=0;r->completed=1;return r;}
static int valid_range(uint64_t lba,uint32_t n,uint64_t cap){return n&&lba<cap&&(uint64_t)n<=cap-lba;}
int main(void){
 struct bio b={0};assert(!bio_add(&b,0x1000,1024));assert(!bio_add(&b,0x2000,1024));assert(b.bytes==2048&&!limits(&b,4096,4,512));
 struct bio bad={0};assert(bio_add(&bad,0x1000,0)==-EINVAL);
 struct bio mis={0};assert(!bio_add(&mis,0x1001,512));assert(limits(&mis,4096,4,512)==-EINVAL);
 struct bio huge={0};assert(!bio_add(&huge,0x4000,4096));assert(limits(&huge,2048,4,512)==-EINVAL);
 struct queue q={0};struct req r[5]={0};for(unsigned i=0;i<4;i++){r[i].tag=i;r[i].lba=100+i;r[i].sectors=8;assert(!submit(&q,&r[i]));}
 assert(submit(&q,&r[4])==-EBUSY);struct req*d=complete_one(&q);assert(d==&r[0]&&d->completed&&!d->in_flight);assert(!submit(&q,&r[4]));
 for(unsigned i=1;i<5;i++)assert(complete_one(&q)==&r[i]);assert(!complete_one(&q));
 assert(valid_range(10,8,100));assert(!valid_range(95,8,100));assert(!valid_range(UINT64_MAX-1,8,UINT64_MAX));
 struct req f={.flush=1,.write=1,.fua=1};assert(f.flush&&f.fua);
 puts("PASS: bio segments and byte accounting");puts("PASS: zero-length rejection");puts("PASS: DMA alignment and queue-limit validation");puts("PASS: ring capacity and backpressure");puts("PASS: completion ownership and ring wrap");puts("PASS: LBA range overflow checks");puts("PASS: flush/FUA intent representation");puts("SUMMARY: 7 checks, 0 failures");
}