static u32 written;static u8 logerr;
static u8 english=1,bell,logging=0,diskerr;
#define T(p,e) (english?(e):(p))
#ifdef HOST_TEST
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
static int io(u16 ax,u16 b,u16 c,void*d){
 switch(ax){
 case 0x3d00:return open(d,O_RDONLY);
 case 0x3d02:return open(d,O_RDWR);
 case 0x3c00:return open(d,O_WRONLY|O_CREAT|O_TRUNC,0600);
 case 0x5b00:return open(d,O_CREAT|O_EXCL|O_RDWR,0600);
 case 0x4000:return write(b,d,c);
 case 0x3f00:return read(b,d,c);
 case 0x4202:return lseek(b,0,SEEK_END)<0?-1:0;
 default:return close(b);}
}
#else
static int io(u16 ax,u16 b,u16 c,void*d){
 u16 err,dx=(u16)(u32)d;
 __asm__ volatile("int $0x21; sbbw %1,%1":"+a"(ax),"=&r"(err),"+d"(dx):"b"(b),"c"(c):"cc","memory");
 return err?-1:(int)ax;
}
#endif
static int validbaud(u32 b){return b==4800||b==9600||b==19200||b==38400||b==57600||b==115200;}
static void settings(int save){
 u8 buf[12+RULES*83]={77,84,52};unsigned i,j;int h,n;u32 b;
 h=io(save?0x3c00:0x3d00,0,0,"MESHTERM.CFG");
 if(h<0){if(save)diskerr=1;return;}
 if(save){
 buf[3]=com;buf[4]=theme;buf[5]=english;buf[6]=bell;buf[7]=rule_count|(logging<<7);
 for(i=0;i<4;i++)buf[8+i]=baud>>(8*i);
 for(i=0;i<rule_count;i++){u8*q=buf+12+i*83;q[0]=rules[i].kind;q[1]=rules[i].enabled;
 for(j=0;j<80&&rules[i].value[j];j++)q[2+j]=rules[i].value[j];}
 }
 n=io(save?0x4000:0x3f00,h,sizeof buf,buf);
 if(io(0x3e00,h,0,0)<0||n!=(int)sizeof buf){diskerr=1;return;}
 if(save)return;
 b=le32(buf+8);
 if(!same(buf,(const u8*)"MT4",3)||!validbaud(b)||buf[3]<1||buf[3]>4||buf[4]>2||buf[5]>1||buf[6]>1||(buf[7]&127)>RULES){diskerr=1;return;}
 com=buf[3];theme=buf[4];english=buf[5];bell=buf[6];logging=buf[7]>>7;rule_count=buf[7]&127;baud=b;
 for(i=0;i<rule_count;i++){u8*q=buf+12+i*83;rules[i].kind=q[0];rules[i].enabled=q[1]&&q[2]&&(q[0]==1||q[0]==2);copy(rules[i].value,(char*)q+2,80);}
}
static void filename(char*path,unsigned tag,const u8*k){
 u32 h=2166136261u;unsigned i;
 for(i=0;i<32;i++)h=(h^identity[i])*16777619u;
 if(tag==256){for(i=0;i<6;i++)h=(h^k[i])*16777619u;}
 else h=(h^channel_token[tag-1]^tag)*16777619u;
 for(i=0;i<8;i++){path[7-i]=hex[h&15];h>>=4;}
 copy(path+8,tag==256?".DM":".CH",4);
}
static int openlog(char*path){
 int h=io(0x3d02,0,0,path);
 if(h<0)h=io(0x5b00,0,0,path);
 if(h<0){logerr=1;return -1;}
 if(io(0x4202,h,0,0)<0){io(0x3e00,h,0,0);logerr=2;return -1;}
 return h;
}
static int tailpos(int h){
#ifdef HOST_TEST
 off_t size=lseek(h,0,SEEK_END);
 return size>=0&&lseek(h,size>5248?size-5248:0,SEEK_SET)>=0;
#else
 u16 ax=0x4202,dx=0,err;u32 start;
 __asm__ volatile("int $0x21; sbbw %1,%1":"+a"(ax),"=&r"(err),"+d"(dx):"b"((u16)h),"c"((u16)0):"cc","memory");
 if(err)return 0;
 start=((u32)dx<<16)|ax;start=start>5248?start-5248:0;
 return io(0x4200,h,start>>16,(void*)(u32)(u16)start)>=0;
#endif
}
static void archive(const char*s,unsigned tag,const u8*k){
 char path[13],row[83];int h;unsigned n;
 if(!logging||demo||!identified||!tag||tag>256)return;
 filename(path,tag,k);h=openlog(path);
 if(h<0)return;
 copy(row,s,80);n=slen(row);row[n++]=13;row[n++]=10;
 if(io(0x4000,h,n,row)!=(int)n)logerr=3;
 else logerr=0;
 if(io(0x3e00,h,0,0)<0)logerr=4;
 if(!logerr)written++;
}
static void notify_rx(void){
#ifndef HOST_TEST
 if(bell&&!demo){u16 ax=0x0200,dx=7;__asm__ volatile("int $0x21":"+a"(ax),"+d"(dx)::"cc","memory");}
#endif
}
