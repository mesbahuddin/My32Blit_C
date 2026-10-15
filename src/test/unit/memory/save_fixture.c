#include "engine/save.h"
#include "engine/file.h"
#include "ff.h"
#include <string.h>
#include <stdarg.h>
#include <stdio.h>

#define FILES 32
#define FILE_BYTES 2048
char fs_paths[FILES][100];
uint8_t fs_data[FILES][FILE_BYTES];
uint32_t fs_used[FILES], fs_lengths[FILES];
uint32_t fs_fail_open, fs_fail_close, fs_fail_unlink, fs_fail_mkdir, fs_fail_seek;
uint32_t fs_fail_read_at, fs_fail_write_at, fs_fail_rename_at, fs_short_read, fs_short_write;
uint32_t fs_reads, fs_writes, fs_renames;
char save_identity[64], save_lookup[100];
uint8_t save_input[1024], save_output[1024];
uint32_t save_size;
int save_slot;
static blit_file_t append_file;

void *memcpy(void *d, const void *s, size_t n) { uint8_t *a=d; const uint8_t *b=s; while(n--) *a++=*b++; return d; }
void *memset(void *d, int v, size_t n) { uint8_t *a=d; while(n--) *a++=(uint8_t)v; return d; }
int strcmp(const char *a,const char *b) { while(*a && *a==*b){++a;++b;} return (unsigned char)*a-(unsigned char)*b; }
char *strcpy(char *d,const char *s) {char *start=d; while((*d++=*s++)){} return start;}
static int find(const char *name) {for(int i=0;i<FILES;++i) if(fs_used[i]&&!strcmp(name,fs_paths[i]))return i;return -1;}
FRESULT f_open(FIL *f, const TCHAR *name, BYTE mode) {
    if(fs_fail_open) return FR_DISK_ERR;
    int index=find(name);
    if(index<0 && !(mode&(FA_CREATE_ALWAYS|FA_OPEN_ALWAYS)))return FR_NO_FILE;
    if(index<0){for(index=0;index<FILES&&fs_used[index];++index){} if(index==FILES)return FR_TOO_MANY_OPEN_FILES;fs_used[index]=1;fs_lengths[index]=0;strcpy(fs_paths[index],name);}
    if(mode&FA_CREATE_ALWAYS) fs_lengths[index]=0;
    f->obj.id=(WORD)(index+1);f->obj.objsize=fs_lengths[index];f->fptr=(mode&0x20)?fs_lengths[index]:0;f->flag=mode;return FR_OK;
}
FRESULT f_close(FIL *f){(void)f;return fs_fail_close?FR_DISK_ERR:FR_OK;}
FRESULT f_lseek(FIL *f, FSIZE_t position){if(fs_fail_seek)return FR_DISK_ERR;f->fptr=position;return FR_OK;}
FRESULT f_read(FIL *f,void *data,UINT count,UINT *got){
    *got=0;if(++fs_reads==fs_fail_read_at)return FR_DISK_ERR;
    unsigned i=f->obj.id-1; if(f->fptr>=fs_lengths[i])return FR_OK;
    if(count>fs_lengths[i]-f->fptr)count=fs_lengths[i]-f->fptr;
    if(fs_short_read&&count)--count;
    memcpy(data,fs_data[i]+f->fptr,count);f->fptr+=count;*got=count;return FR_OK;
}
FRESULT f_write(FIL *f,const void *data,UINT count,UINT *wrote){
    *wrote=0;if(++fs_writes==fs_fail_write_at)return FR_DISK_ERR;
    unsigned i=f->obj.id-1;if(f->fptr+count>FILE_BYTES)return FR_DISK_ERR;
    if(fs_short_write&&count)--count;
    memcpy(fs_data[i]+f->fptr,data,count);f->fptr+=count;
    if(f->fptr>fs_lengths[i])fs_lengths[i]=f->fptr;
    f->obj.objsize=fs_lengths[i];*wrote=count;return FR_OK;
}
FRESULT f_rename(const TCHAR *old,const TCHAR *name){
    if(++fs_renames==fs_fail_rename_at)return FR_DISK_ERR;
    int i=find(old);if(i<0)return FR_NO_FILE;if(find(name)>=0)return FR_EXIST;
    strcpy(fs_paths[i],name);return FR_OK;
}
FRESULT f_unlink(const TCHAR *name){if(fs_fail_unlink)return FR_DISK_ERR;int i=find(name);if(i<0)return FR_NO_FILE;fs_used[i]=0;return FR_OK;}
FRESULT f_mkdir(const TCHAR *name){(void)name;return fs_fail_mkdir?FR_DISK_ERR:FR_OK;}
uint32_t save_context(void){blit_save_set_context(save_identity);return blit_save_current_identity()!=0;}
uint32_t save_bind(void){return blit_set_save_identity(save_identity);}
uint32_t save_write(void){return blit_save_data(save_input,save_size,save_slot);}
uint32_t save_read(void){return blit_load_data(save_output,save_size,save_slot);}
uint32_t save_remove(void){return blit_remove_save(save_slot);}
uint32_t save_find(void){return (uint32_t)(find(save_lookup)+1);}
uint32_t append_open(uint32_t mode){append_file=blit_file_open("/p4_log.txt",(int)mode);return append_file.fh!=0;}
uint32_t append_write(uint32_t offset){return (uint32_t)blit_file_write(&append_file,offset,save_size,save_input);}
uint32_t append_close(void){return blit_file_close_checked(&append_file);}
uint32_t append_close_all(void){blit_file_close_all();return 0;}

int snprintf(char *dest,size_t capacity,const char *format,...) {
    va_list args;va_start(args,format);size_t used=0;
    while(*format){
        const char *text;char number[16];char one[2]={0,0};
        if(*format=='%'&&format[1]=='s'){text=va_arg(args,const char *);format+=2;}
        else if(*format=='%'&&format[1]=='d'){
            int n=va_arg(args,int);unsigned u=(unsigned)(n<0?-n:n);unsigned k=0;
            do{number[k++]=(char)('0'+u%10);u/=10;}while(u);
            if(n<0)number[k++]='-';for(unsigned i=0;i<k/2;++i){char c=number[i];number[i]=number[k-i-1];number[k-i-1]=c;}number[k]=0;text=number;format+=2;
        }else{one[0]=*format++;text=one;}
        while(*text){if(used+1<capacity)dest[used]=*text;++used;++text;}
    }
    if(capacity)dest[used<capacity?used:capacity-1]=0;va_end(args);return (int)used;
}
uint32_t save_seed(void){
    FIL f;UINT wrote=0;if(f_open(&f,save_lookup,FA_CREATE_ALWAYS|FA_WRITE)!=FR_OK)return 0;
    bool ok=f_write(&f,save_input,save_size,&wrote)==FR_OK&&wrote==save_size;
    return f_close(&f)==FR_OK&&ok;
}
