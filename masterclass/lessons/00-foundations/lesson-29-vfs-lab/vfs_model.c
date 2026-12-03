#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
#define PAGE 4096u
#define MAX_PAGES 8u
struct inode_model { uint64_t size; unsigned refs; bool dirty; };
struct folio_model { uint64_t index; size_t valid; bool uptodate, dirty, writeback, locked; unsigned refs; unsigned char data[PAGE]; };
struct fs_model { struct inode_model ino; struct folio_model pages[MAX_PAGES]; size_t nr; bool mounted; };
static int add_page(struct fs_model *fs,uint64_t index,const char *s){if(fs->nr==MAX_PAGES)return -ENOSPC;struct folio_model *f=&fs->pages[fs->nr++];memset(f,0,sizeof(*f));f->index=index;f->valid=strlen(s);memcpy(f->data,s,f->valid);f->uptodate=true;f->refs=1;return 0;}
static int read_at(struct fs_model *fs,uint64_t off,void *out,size_t len){if(off>=fs->ino.size)return 0;if(len>fs->ino.size-off)len=(size_t)(fs->ino.size-off);size_t done=0;while(done<len){uint64_t pos=off+done,idx=pos/PAGE;size_t in=(size_t)(pos%PAGE),n=PAGE-in;if(n>len-done)n=len-done;bool found=false;for(size_t i=0;i<fs->nr;i++)if(fs->pages[i].index==idx&&fs->pages[i].uptodate){struct folio_model *f=&fs->pages[i];if(in>=f->valid)return (int)done;size_t avail=f->valid-in;if(n>avail)n=avail;memcpy((char*)out+done,f->data+in,n);done+=n;found=true;break;}if(!found)return done?(int)done:-EIO;}return (int)done;}
static int writeback_one(struct fs_model *fs,size_t i){if(i>=fs->nr)return -EINVAL;struct folio_model *f=&fs->pages[i];if(!f->dirty)return 0;f->writeback=true;f->dirty=false;f->writeback=false;return 0;}
int main(void){int fail=0;struct fs_model fs={.ino={.size=11,.refs=1},.mounted=true};char b[16]={0};
#define T(x) do{if(x)printf("PASS %s\n",#x);else{printf("FAIL %s\n",#x);fail++;}}while(0)
T(add_page(&fs,0,"hello world")==0);T(read_at(&fs,0,b,11)==11);T(memcmp(b,"hello world",11)==0);T(read_at(&fs,11,b,1)==0);T(read_at(&fs,6,b,9)==5);T(add_page(&fs,1,"next-page")==0);T(fs.pages[1].index==1);fs.pages[0].dirty=true;fs.ino.dirty=true;T(writeback_one(&fs,0)==0);T(!fs.pages[0].dirty&&!fs.pages[0].writeback);volatile size_t bad=99;T(writeback_one(&fs,bad)==-EINVAL);T(add_page(&fs,2,"x")==0);T(add_page(&fs,3,"x")==0);T(add_page(&fs,4,"x")==0);T(add_page(&fs,5,"x")==0);T(add_page(&fs,6,"x")==0);T(add_page(&fs,7,"x")==0);T(add_page(&fs,8,"x")==-ENOSPC);T(fs.mounted&&fs.ino.refs==1);printf("SUMMARY: %d failure(s)\n",fail);return fail?1:0;}
