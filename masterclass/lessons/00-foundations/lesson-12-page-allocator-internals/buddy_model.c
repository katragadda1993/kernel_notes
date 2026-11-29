/* Educational buddy model; not Linux's allocator. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAX_ORDER 6
#define PAGE_COUNT (1u << MAX_ORDER)
struct pool { bool free[MAX_ORDER + 1][PAGE_COUNT]; bool used[PAGE_COUNT]; unsigned char head_order[PAGE_COUNT]; };
static void init(struct pool *p) { memset(p, 0, sizeof(*p)); p->free[MAX_ORDER][0] = true; }
static unsigned int free_pages(const struct pool *p) {
    unsigned int n=0; for (unsigned int o=0;o<=MAX_ORDER;o++) for (unsigned int s=0;s<PAGE_COUNT;s++) if(p->free[o][s]) n+=1u<<o; return n;
}
static int largest(const struct pool *p) {
    for(int o=MAX_ORDER;o>=0;o--) for(unsigned int s=0;s<PAGE_COUNT;s++) if(p->free[o][s]) return o; return -1;
}
static bool valid(const struct pool *p) {
    bool seen[PAGE_COUNT]={0}; unsigned int n=0;
    for(unsigned int o=0;o<=MAX_ORDER;o++){ unsigned int len=1u<<o;
        for(unsigned int s=0;s<PAGE_COUNT;s++) if(p->free[o][s]){
            if(s%len || s+len>PAGE_COUNT) return false;
            for(unsigned int i=s;i<s+len;i++){ if(seen[i]||p->used[i]) return false; seen[i]=true; n++; }
        }
    }
    for(unsigned int i=0;i<PAGE_COUNT;i++) if(seen[i]==p->used[i]) return false;
    return n==free_pages(p);
}
static int alloc(struct pool *p,unsigned int want) {
    if(want>MAX_ORDER) return -1; unsigned int o=want;
    while(o<=MAX_ORDER){ bool found=false; for(unsigned int s=0;s<PAGE_COUNT;s++) if(p->free[o][s]){found=true;break;} if(found)break; o++; }
    if(o>MAX_ORDER)return -1; unsigned int start=0; while(!p->free[o][start])start++; p->free[o][start]=false;
    while(o>want){ o--; p->free[o][start+(1u<<o)]=true; }
    for(unsigned int i=start;i<start+(1u<<want);i++){if(p->used[i])return -1;p->used[i]=true;}
    p->head_order[start]=(unsigned char)(want+1); if(!valid(p))exit(2); return (int)start;
}
static bool release(struct pool *p,unsigned int start,unsigned int o) {
    if(o>MAX_ORDER||start>=PAGE_COUNT||start%(1u<<o)||start+(1u<<o)>PAGE_COUNT||p->head_order[start]!=o+1)return false;
    for(unsigned int i=start;i<start+(1u<<o);i++)if(!p->used[i])return false;
    for(unsigned int i=start;i<start+(1u<<o);i++)p->used[i]=false; p->head_order[start]=0;
    while(o<MAX_ORDER){unsigned int b=start^(1u<<o);if(!p->free[o][b])break;p->free[o][b]=false;if(b<start)start=b;o++;}
    p->free[o][start]=true;if(!valid(p))exit(3);return true;
}
static void show(const char *s,const struct pool *p){printf("%-30s free_pages=%2u largest_order=%d\n",s,free_pages(p),largest(p));}
int main(void){
    struct pool p; puts("Buddy allocator model: 64 base pages, 4 KiB each (256 KiB total)");init(&p);show("initial",&p);
    int a=alloc(&p,2),b=alloc(&p,3);if(a!=0||b!=8)return 1;
    printf("alloc order 2 -> start=%d pages=4\n",a);printf("alloc order 3 -> start=%d pages=8\n",b);show("after split allocations",&p);
    if(!release(&p,(unsigned int)a,2)||!release(&p,(unsigned int)b,3))return 1;show("after coalescing frees",&p);
    init(&p);int singles[PAGE_COUNT];for(unsigned int i=0;i<PAGE_COUNT;i++){singles[i]=alloc(&p,0);if(singles[i]<0)return 1;}
    for(unsigned int i=0;i<PAGE_COUNT;i+=2)if(!release(&p,(unsigned int)singles[i],0))return 1;
    show("fragmented: free every other page",&p);printf("request order 3 (8 contiguous pages) -> %s\n",alloc(&p,3)<0?"FAIL as expected":"unexpected success");
    for(unsigned int i=1;i<PAGE_COUNT;i+=2)if(!release(&p,(unsigned int)singles[i],0))return 1;
    show("after freeing remaining pages",&p);printf("request order 3 after coalescing -> start=%d\n",alloc(&p,3));
    puts("PASS: split, allocate, free, coalesce and fragmentation invariants");return 0;
}
