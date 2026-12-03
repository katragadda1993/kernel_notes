#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#define RING 8u
struct desc { uint64_t dma; uint32_t len; bool own; };
struct queue { struct desc d[RING]; unsigned prod, cons; };
static bool submit(struct queue *q,uint64_t dma,uint32_t len){unsigned n=(q->prod+1u)%RING;if(!len||n==q->cons||q->d[q->prod].own)return false;q->d[q->prod]=(struct desc){dma,len,true};q->prod=n;return true;}
static bool complete(struct queue *q){if(q->cons==q->prod||!q->d[q->cons].own)return false;q->d[q->cons].own=false;q->cons=(q->cons+1u)%RING;return true;}
static unsigned poll_work(unsigned pending,unsigned budget){return pending<budget?pending:budget;}
static bool xdp_head_ok(int headroom,int delta,int capacity){int n=headroom+delta;return n>=0&&n<capacity;}
int main(void){struct queue q={0};unsigned pass=0;
#define CHECK(x,s) do{if(!(x)){fprintf(stderr,"FAIL: %s\n",s);return 1;}puts("PASS: " s);pass++;}while(0)
CHECK(submit(&q,0x1000,1500),"TX descriptor published");
CHECK(q.d[0].own&&q.prod==1,"ownership transfers to device");
CHECK(complete(&q)&&!q.d[0].own,"completion returns descriptor ownership");
CHECK(!submit(&q,0x2000,0),"zero-length descriptor rejected");
for(unsigned i=0;i<RING-1;i++)CHECK(submit(&q,0x3000+i*0x100,64),"bounded ring accepts available slot");
CHECK(!submit(&q,0x9000,64),"full ring rejects overwrite");
CHECK(complete(&q),"consumer advances on completion");
CHECK(submit(&q,0xa000,64),"ring slot reusable after completion");
CHECK(poll_work(12,8)==8,"NAPI poll respects budget");
CHECK(poll_work(3,8)==3,"NAPI poll reports drained work below budget");
CHECK(xdp_head_ok(64,-32,2048),"XDP head adjustment within bounds");
CHECK(!xdp_head_ok(8,-32,2048),"XDP head adjustment before buffer rejected");
printf("SUMMARY: %u checks passed (userspace ownership model only)\n",pass);return 0;}
