#ifndef HOST_TEST
static inline void out(u16 p,u8 a){__asm__ volatile("outb %0,%1"::"a"(a),"Nd"(p));}
static inline u8 in(u16 p){u8 a;__asm__ volatile("inb %1,%0":"=a"(a):"Nd"(p));return a;}
static u8 segbyte(u16 seg,u32 off){u8 a;__asm__ volatile("pushw %%es; movw %1,%%es; movb %%es:(%2),%0; popw %%es":"=q"(a):"r"(seg),"r"(off):"memory");return a;}
/* 386+ FS/ES copies into the DOS allocation immediately above the
   64 KiB near segment. Each channel name occupies 33 bytes. */
static u16 aux_segment(void){u16 seg;__asm__ volatile("movw %%cs,%0; addw $0x1000,%0":"=r"(seg)::"cc");return seg;}
static void channel_read(u16 offset,char*d){
 u32 src=offset,dst=(u32)d,n=33;u16 seg=aux_segment();
 __asm__ volatile("pushw %%fs; pushw %%es; pushw %%ds; popw %%es; movw %3,%%fs; cld; fs rep movsb; popw %%es; popw %%fs":"+S"(src),"+D"(dst),"+c"(n):"r"(seg):"cc","memory");
}
static void channel_write(u16 offset,const char*s){
 u32 src=(u32)s,dst=offset,n=33;u16 seg=aux_segment();
 __asm__ volatile("pushw %%es; movw %3,%%es; cld; rep movsb; popw %%es":"+S"(src),"+D"(dst),"+c"(n):"r"(seg):"cc","memory");
}
static u32 ticks(void){u32 x;__asm__ volatile("pushw %%es; movw $0x40,%%ax; movw %%ax,%%es; movl %%es:0x6c,%0; popw %%es":"=r"(x)::"eax","memory");return x;}
static void video(u16 ax){__asm__ volatile("int $0x10":"+a"(ax)::"bx","cx","dx","memory","cc");}
static void cell(unsigned row,unsigned col,u8 c,u8 color){u32 off=160*row+2*col;u16 v=(u16)(c|((u16)color<<8));__asm__ volatile("pushw %%es; movw $0xb800,%%ax; movw %%ax,%%es; movw %0,%%es:(%1); popw %%es"::"r"(v),"r"(off):"eax","memory");}
/* The DOS console returns 00, scan for special keys. All other
   bytes, including E0 and F0, are genuine code-page characters. */
static u8 bios_keyboard, extended_pending;
static u16 segword(u16 seg,u32 off){u16 a;__asm__ volatile("pushw %%es; movw %1,%%es; movw %%es:(%2),%0; popw %%es":"=r"(a):"r"(seg),"r"(off):"memory");return a;}
static u16 key(void){
 u16 ax,dx;u8 avail;
 if(bios_keyboard){
  ax=0x1100;
  __asm__ volatile("int $0x16; setnz %1":"+a"(ax),"=qm"(avail)::"cc","memory");
  if(!avail)return 0;
  ax=0x1000;
  __asm__ volatile("int $0x16":"+a"(ax)::"cc","memory");
  return bios_event(ax);
 }
 /* DOSBox simulates overhead for INT 21h input. Avoid it when the
    BIOS keyboard queue is empty, especially at 115200 baud. */
 if(!extended_pending&&segword(0x40,0x1a)==segword(0x40,0x1c))return 0;
 ax=0x0600;dx=0x00ff;
 __asm__ volatile("int $0x21; setnz %1":"+a"(ax),"=qm"(avail),"+d"(dx)::"cc","memory");
 return console_event(&extended_pending,avail,(u8)ax);
}
/* Avoid resetting the already loaded code-page font in mode 3. */
static u16 saved_cursor;
static void screen_enter(void){
 u16 ax,bx,cx,dx;
 u8 rows=segbyte(0x40,0x84);
 if(segbyte(0x40,0x49)!=3||segbyte(0x40,0x4a)!=80||segbyte(0x40,0x4b)!=0||(rows&&rows!=24))video(3);
 if(segbyte(0x40,0x62)!=0)video(0x0500);
 ax=0x0300;bx=0;
 __asm__ volatile("int $0x10":"+a"(ax),"+b"(bx),"=c"(cx),"=d"(dx)::"cc","memory");
 saved_cursor=cx;
 ax=0x0100;cx=0x2000;
 __asm__ volatile("int $0x10":"+a"(ax),"+c"(cx)::"memory","cc");
}
static void screen_leave(void){
 u16 ax=0x0600,bx=0x0700,cx=0,dx=0x184f;
 __asm__ volatile("int $0x10":"+a"(ax),"+b"(bx),"+c"(cx),"+d"(dx)::"cc","memory");
 ax=0x0100;cx=saved_cursor;
 __asm__ volatile("int $0x10":"+a"(ax),"+c"(cx)::"cc","memory");
 ax=0x0200;bx=dx=0;
 __asm__ volatile("int $0x10":"+a"(ax),"+b"(bx),"+d"(dx)::"cc","memory");
}
static int tx(u8 b){unsigned long retry=200000;while(retry--){if(in(port+5)&32){out(port,b);return 1;}}return 0;}
#else
static u32 fake_ticks;static u8 wire[2048];static unsigned wire_n;
static u32 ticks(void){return fake_ticks;}
static int tx(u8 b){if(wire_n>=sizeof wire)return 0;wire[wire_n++]=b;return 1;}
#endif
