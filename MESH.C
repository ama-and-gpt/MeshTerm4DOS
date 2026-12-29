/* MeshTerm4DOS 0.4.2-beta | Copyright (c) 2026 Ama | MIT */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
#define MAX_FRAME 512
#define ROWS 19
#define HIST 64
#define MAX_TEXT 133
#define CHANNELS 256
#define CONTACTS 510
#define RULES 8
enum {IDLE,STARTING,POLLING,SENDING,CLOCKING,DEVICE,CHANNEL,CONTACT,BATTERY,BOOT_WAIT,WRITE_CH,CHECK_CH};
enum {CHAT,CH_LIST,DM_LIST,INFO,FILTERS,FILTER_EDIT,HELP,QUIT,REPLY,ACTIVITY,NEWNAME,NEWKEY,CONFIRM,ARCHIVE};
u16 psp;
static u16 port, max_channels=1, slot, nc, contact_sel, list_sel, battery;
static u32 baud=115200, freq, bw, blocked, contact_expected;
static u8 sf, cr, power, com=1, theme=0, channel=0, online=0, demo=0,
  contacts_ok, contacts_started, channel_errors, loading, stage, fw, dm_mode, mode,
  rule_type, rule_count, selection, boot_attempts;
static u8 attr[]={0x06,0x02,0x07};
static char history[HIST][81], node[33], status[81], input[MAX_TEXT+1];
static u8 node_bytes, known[CHANNELS], identity[32], identified, unread[CHANNELS];
static u32 channel_token[CHANNELS];
#ifdef HOST_TEST
static char channels[CHANNELS][33]; /* Native names live in an auxiliary DOS segment. */
#endif
typedef struct {u8 key[6], type;
#ifdef HOST_TEST
 char name[33];
#endif
} Contact;
static Contact contacts[CONTACTS];
typedef struct {u8 kind,enabled;char value[81];u32 hits;} Rule;
static Rule rules[RULES];
static char rule_input[81];
static u8 rule_len;
static unsigned count, first, scroll, editlen;
/* Zero means not replyable; 1..255 channel+1; 257+ contact index. */
static u16 reply_tags[HIST], view_tag[HIST];
static u32 view_token[HIST];
static u8 view_key[HIST][6], ack_key[6];
static unsigned reply_slot=HIST;
static u8 dirty=1,pending,want_poll,phase,send_queued,ack_wait;
static u32 ack_code,ack_deadline,deadline,next_poll,last_rx,stamp;
static u16 length,pos;
static u8 frame[MAX_FRAME];
static const char hex[]="0123456789ABCDEF";
#include "CP850.H"
/* Host-testable normalisation: only a DOS 00 prefix introduces a scan. */
static u16 console_event(u8*ext,int available,u8 byte){
 if(!available)return 0;
 if(*ext){*ext=0;return (u16)byte<<8;}
 if(!byte){*ext=1;return 0;}
 return byte;
}
/* Enhanced BIOS fallback: E0 is a navigation marker only for those scans. */
static u16 bios_event(u16 raw){
 u8 c=(u8)raw,s=raw>>8;
 if(c==0xe0&&(s==72||s==80||s==75||s==77||s==73||s==81||s==71||s==79||s==82||s==83))return raw&0xff00;
 return c?c:raw;
}
#include "HW.H"
static unsigned slen(const char*s){unsigned i=0;while(s[i])i++;return i;}
static void copy(char*d,const char*s,unsigned max){unsigned i=0;while(i<max&&s[i]){d[i]=s[i];i++;}d[i]=0;}
static void add(char*d,const char*s,unsigned max){unsigned n=slen(d);if(n<max)copy(d+n,s,max-n);}
static int same(const u8*a,const u8*b,unsigned n){while(n--)if(*a++!=*b++)return 0;return 1;}
static u32 le32(const u8*p){return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);}
static void decimal(char*d,u32 n){char rev[11];unsigned i=0,j;do{rev[i++]='0'+n%10;n/=10;}while(n);for(j=0;j<i;j++)d[j]=rev[i-1-j];d[i]=0;}
static void number(char*d,u32 n,unsigned max){char s[11];decimal(s,n);add(d,s,max);}
static void say(const char*s){copy(status,s,80);dirty=1;}
static void channel_set(unsigned i,const char*s){char name[33];unsigned j;
 for(j=0;j<sizeof name;j++)name[j]=0;
 copy(name,s,32);
#ifdef HOST_TEST
 copy(channels[i],name,32);
#else
 channel_write(i*33,name);
#endif
 known[i]=name[0]?2:1;
}
static void channel_get(unsigned i,char*d){
#ifdef HOST_TEST
 copy(d,channels[i],32);
#else
 channel_read(i*33,d);
#endif
 d[32]=0;
}
static void putcontact(unsigned i,const char*s){
#ifdef HOST_TEST
 copy(contacts[i].name,s,32);
#else
 channel_write(8448+i*33,s);
#endif
}
static const char*getcontact(unsigned i){
#ifdef HOST_TEST
 return contacts[i].name;
#else
 static char name[33];channel_read(8448+i*33,name);name[32]=0;return name;
#endif
}
#include "DISK.H"
static u32 channel_hash(const u8*p){unsigned i;u32 h=2166136261u;for(i=0;i<48;i++){h^=p[i];h*=16777619u;}return h;}
static int visible(unsigned i){
 unsigned t=view_tag[i];
 if(mode==ACTIVITY||!t)return 1;
 if(dm_mode)return t>=256&&t!=65535&&contact_sel<nc&&contacts_ok&&same(view_key[i],contacts[contact_sel].key,6);
 return t==channel+1u&&known[channel]==2&&view_token[i]==channel_token[channel];
}
static char cached[13];static unsigned prior;static u8 logged[HIST];
static unsigned visible_count(void){unsigned i,n=mode==CHAT?prior:0;for(i=0;i<count;i++)if(visible((first+i)%HIST))n++;return n;}
static unsigned log_line(const char*s,unsigned tag,const u8*key){
 unsigned index=(first+count)%HIST,i;
 u32 before=written;
 if(count==HIST&&logged[index]&&visible(index))cached[0]=0;
 if(reply_slot==index)reply_slot=HIST;
 reply_tags[index]=0;view_tag[index]=tag;
 view_token[index]=tag&&tag<256?channel_token[tag-1]:0;
 if(key)for(i=0;i<6;i++)view_key[index][i]=key[i];
 if(count==HIST)first=(first+1)%HIST;else count++;
 archive(s,tag,key);logged[index]=written!=before;copy(history[index],s,80);if(scroll&&visible(index)&&scroll<count+prior-1)scroll++;dirty=1;return index;
}
static void line(const char*s){log_line(s,0,0);}
static __attribute__((unused)) const char* hist(unsigned n){return history[(first+n)%HIST];}
static u8 doschar(u32 c){unsigned i;if(c>=32&&c<=126)return c;if(c==9||c==10||c==13)return ' ';for(i=0;i<128;i++)if(cp850[i]==c)return 128+i;return '?';}
/* Strict UTF-8 decode: never emit control bytes or partial characters. */
static unsigned decode(char*d,unsigned cap,const u8*s,unsigned n){
 unsigned i=0,j=0,k,need;u32 c,min;u8 b;
 while(i<n&&s[i]&&j<cap){
  b=s[i++];c=b;need=0;min=0;
  if(b>=0xc2&&b<=0xdf){c=b&31;need=1;min=0x80;}
  else if(b>=0xe0&&b<=0xef){c=b&15;need=2;min=0x800;}
  else if(b>=0xf0&&b<=0xf4){c=b&7;need=3;min=0x10000;}
  else if(b>=0x80)c=0xfffd;
  if(need){for(k=0;k<need&&i<n&&(s[i]&0xc0)==0x80;k++){c=(c<<6)|(s[i++]&63);}
   if(k!=need||c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))c=0xfffd;}
  d[j++]=doschar(c);
 }d[j]=0;return j;
}
static unsigned encode(u8*d,unsigned cap,const char*s){
 unsigned j=0;u32 c;u8 b;unsigned i;
 for(i=0;s[i];i++){b=(u8)s[i];c=b<128?b:cp850[b-128];if(c<32||c==127)return cap+1;
  if(c<128){if(j+1>cap)return cap+1;if(d)d[j]=c;j++;}
  else if(c<2048){if(j+2>cap)return cap+1;if(d){d[j]=0xc0|(c>>6);d[j+1]=0x80|(c&63);}j+=2;}
  else{if(j+3>cap)return cap+1;if(d){d[j]=0xe0|(c>>12);d[j+1]=0x80|((c>>6)&63);d[j+2]=0x80|(c&63);}j+=3;}
 }return j;
}
static int eqfold(const char*a,const char*b){while(*a&&*b&&lower850[(u8)*a]==lower850[(u8)*b]){a++;b++;}return !*a&&!*b;}
static int contains(const char*a,const char*b){const char*p,*q;for(;*a;a++){p=a;q=b;while(*p&&*q&&lower850[(u8)*p]==lower850[(u8)*q]){p++;q++;}if(!*q)return 1;}return 0;}
static int filtered(const char*sender,const char*body){
 unsigned i;for(i=0;i<rule_count;i++)if(rules[i].enabled&&
  (rules[i].kind==1?(*sender&&eqfold(sender,rules[i].value)):contains(body,rules[i].value))){
   rules[i].hits++;blocked++;dirty=1;return 1;
  }return 0;
}
static unsigned message(const char*prefix,const char*body,unsigned tag,const u8*key){char s[81];unsigned index=(first+count)%HIST,i=0,j=0;while(prefix[i]&&i<80){s[i]=prefix[i];i++;}
 while(body[j]){if(i==80){s[i]=0;log_line(s,tag,key);i=0;s[i++]=' ';s[i++]=' ';}s[i++]=body[j++];}s[i]=0;log_line(s,tag,key);return index;}
static void chname(char*d,unsigned ch){if(ch<CHANNELS&&known[ch]==2)channel_get(ch,d);else {copy(d,"CH ",32);number(d,ch,32);}}
static void prefix(char*d,const char*name){copy(d,"[",40);add(d,name,40);add(d,"] ",40);}
static void keyhex(char*d,const u8*p){unsigned i;for(i=0;i<6;i++){d[i*2]=hex[p[i]>>4];d[i*2+1]=hex[p[i]&15];}d[12]=0;}
static int contact_match(const u8*p){int found=-1;unsigned i;for(i=0;i<nc;i++)if(same(contacts[i].key,p,6)){if(found>=0)return -1;found=i;}return found;}
static void sendername(char*d,const u8*p){int i=contact_match(p);if(contacts_ok&&i>=0&&getcontact(i)[0])copy(d,getcontact(i),32);else keyhex(d,p);}
static int ready_channel(unsigned i){return i<max_channels&&known[i]==2;}
static unsigned channel_limit(void){return node_bytes>25?158-node_bytes:MAX_TEXT;}
static unsigned text_limit(void){return dm_mode?MAX_TEXT:channel_limit();}
static int elapsed(u32 now,u32 then){return now>=then||then-now>0x100000;}
static int request(const u8*p,u16 n,u8 kind){unsigned i;if(pending||demo)return 0;if(!tx(0x3c)||!tx(n&255)||!tx(n>>8))goto fail;for(i=0;i<n;i++)if(!tx(p[i]))goto fail;pending=kind;deadline=ticks()+(kind==STARTING?91:55);return 1;fail:say(T("Erro na UART. F5 para tentar novamente.","UART error. F5 to retry."));online=0;loading=0;return 0;}
/* Only initial read-only handshake is retried: never resend chat. */
static void boot_reset(void){unsigned i;
 phase=0;online=0;max_channels=1;slot=0;node[0]=0;want_poll=0;send_queued=0;ack_wait=0;contacts_ok=0;loading=1;stage=0;nc=0;channel_errors=0;battery=0;fw=0;dm_mode=0;
 for(i=0;i<CHANNELS;i++){known[i]=0;unread[i]=0;}
 /* Never reply to a potentially reused slot/key after a radio refresh. */
 for(i=0;i<HIST;i++)reply_tags[i]=0;
 reply_slot=HIST;
}
static void boot_retry(void){
 pending=0;phase=0;online=0;send_queued=0;
 if(boot_attempts>=3){loading=0;say(T("Sem APP_START (3 tentativas). F5 para religar.","No APP_START after 3 tries. F5 to reconnect."));return;}
 boot_reset();pending=BOOT_WAIT;deadline=ticks()+36;say(T("A aguardar o radio para nova tentativa...","Waiting to retry..."));
}
static void boot_send(void){
 static const u8 cmd[]={1,0,0,0,0,0,0,0,'M','e','s','h','T','e','r','m','4','D','O','S'};
 char s[40]="APP_START: tentativa 0/3...";
 pending=0;phase=0;boot_attempts++;
 if(!request(cmd,sizeof cmd,STARTING)){boot_retry();return;}
 s[21]='0'+boot_attempts;say(s);
}
static void start(void){
 boot_reset();boot_attempts=0;pending=BOOT_WAIT;
 deadline=ticks()+55;say(T("A aguardar estabilizacao do radio (3 s)...","Waiting for radio (3 s)..."));
}
static void poll(void){static const u8 cmd=10;if(request(&cmd,1,POLLING))want_poll=0;}
static void sync_next(void){
 u8 cmd[2];unsigned i;
 if(!loading||pending||!online)return;
 if(stage==1){if(slot<max_channels){cmd[0]=31;cmd[1]=slot;if(request(cmd,2,CHANNEL))say(T("A ler nomes dos canais...","Reading channel names..."));return;}stage=2;}
 if(stage==2){cmd[0]=4;nc=0;contacts_started=0;contact_expected=0;contacts_ok=0;stage=3;if(request(cmd,1,CONTACT))say(T("A ler contactos...","Reading contacts..."));return;}
 if(stage==3){cmd[0]=20;stage=4;request(cmd,1,BATTERY);return;}
 if(stage==4){loading=0;want_poll=1;if(!ready_channel(channel)){for(i=0;i<max_channels;i++)if(ready_channel(i)){channel=i;break;}}
  if(channel_errors||!contacts_ok)say(T("Ligado. Leitura parcial; F5 actualiza.","Connected. Partial data. F5 to refresh."));else say(T("Ligado. F1 canais, F4 contactos, ENTER envia.","Connected. F1 channels, F4 contacts, ENTER sends."));}
}
static void complete_poll(void){if(pending==POLLING){pending=0;want_poll=1;}}
/* Extract the same name/body separator used by Python MeshTerm.
   Reject lossy Unicode conversion, missing/non-valid names and brackets. */
static int valid_sender(const char*s){
 unsigned i,n=slen(s);
 if(!n||n>32||s[0]==' '||s[n-1]==' '||eqfold(s,"Canal"))return 0;
 for(i=0;i<n;i++)if(s[i]=='['||s[i]==']')return 0;
 return 1;
}
static void show_rx_channel(const u8*p,unsigned n,unsigned ch){
 char body[161],name[33],pref[41],sender[81];u8 raw[32];unsigned i,j,index,k;
 decode(body,160,p,n);sender[0]=0;
 for(i=0;i<80&&body[i];i++)if(body[i]==':'&&body[i+1]==' '){for(j=0;j<i;j++)sender[j]=body[j];sender[i]=0;break;}
 if(filtered(sender,*sender?body+i+2:body))return;
 notify_rx();chname(name,ch);prefix(pref,name);index=message(pref,body,ready_channel(ch)?ch+1:65535,0);
 if(ready_channel(ch)&&(dm_mode||channel!=ch)&&unread[ch]<255)unread[ch]++;
 if(ready_channel(ch)&&valid_sender(sender)){
  k=encode(raw,sizeof raw,sender);
  if(k<=sizeof raw&&n>=k+2&&p[k]==':'&&p[k+1]==' '&&same(raw,p,k))reply_tags[index]=ch+1;
 }
}
static void show_rx_dm(const u8*p,unsigned n,const u8*key){
 char body[161],name[33],pref[41],id[13];int i;unsigned index;
 sendername(name,key);keyhex(id,key);decode(body,160,p,n);
 if(filtered(name,body)||(!eqfold(name,id)&&filtered(id,"")))return;
 notify_rx();copy(pref,"DM ",40);add(pref,name,40);add(pref,": ",40);index=message(pref,body,256,key);
 i=contact_match(key);
 if(contacts_ok&&i>=0&&contacts[i].type==1)reply_tags[index]=257+i;
}
static void accepted(const u8*p,unsigned n){
 char name[33],pref[64];
 if(dm_mode){sendername(name,contacts[contact_sel].key);copy(pref,"[DM ",63);add(pref,name,63);add(pref,T("] EU: ","] ME: "),63);
  if(p[0]==6&&n>=10){ack_code=le32(p+2);for(unsigned i=0;i<6;i++)ack_key[i]=contacts[contact_sel].key[i];ack_wait=1;ack_deadline=ticks()+18*((le32(p+6)>120000?120000:le32(p+6))/1000+5);}
 }else{chname(name,channel);prefix(pref,name);add(pref,T("EU: ","ME: "),63);}
 message(pref,input,dm_mode?256:channel+1,dm_mode?contacts[contact_sel].key:0);editlen=0;input[0]=0;send_queued=0;dirty=1;
 say(dm_mode&&ack_wait?T("Aceite pelo radio; aguarda ACK da privada.","Radio accepted. Waiting for DM ACK."):T("Aceite pelo radio (nao confirma entrega).","Radio accepted. Delivery unconfirmed."));
}
static int locked(void);
#include "SETCH.H"
static void handle(const u8*p,unsigned n){unsigned i,off,ch;u8 cmd[13+MAX_TEXT];if(!n)return;if(pending==WRITE_CH&&p[0]==0){u8 q[2]={31,cfgslot};pending=0;if(!request(q,2,CHECK_CH))wipe();return;}
 if(pending==CHECK_CH&&p[0]==18&&n>=50&&p[1]==cfgslot){
 pending=0;if(same(cfg+2,p+2,48)){channel_set(cfgslot,cname);channel_token[cfgslot]=channel_hash(p+2);unread[cfgslot]=0;say(T("Canal confirmado.","Channel verified."));}
 else say(T("Verificacao falhou. F5.","Verification failed. F5."));
 wipe();return;}
 if((pending==WRITE_CH||pending==CHECK_CH)&&p[0]==1){wipe();pending=0;say(T("Erro de canal. F5.","Channel error. F5."));return;}
 switch(p[0]){
 case 5:if(pending!=STARTING||n<58)break;pending=0;online=1;
  if(identified&&!same(identity,p+4,32)){count=first=scroll=0;input[0]=0;editlen=0;line("Novo radio: historico e rascunho limpos.");}
  for(i=0;i<32;i++)identity[i]=p[4+i];
  identified=1;node_bytes=0;while(node_bytes<32&&58u+node_bytes<n&&p[58+node_bytes])node_bytes++;
  decode(node,32,p+58,n-58);freq=le32(p+48);bw=le32(p+52);sf=p[56];cr=p[57];power=p[2];
  {static const u8 query[]={22,3};request(query,2,DEVICE);}break;
 case 13:if(pending==DEVICE){pending=0;fw=n>=2?p[1]:0;if(n>=4&&p[1]>=3&&p[3])max_channels=p[3];stage=1;}break;
 case 18:if(pending==CHANNEL&&n>=50&&p[1]==slot){
  {char name[33];decode(name,32,p+2,32);channel_set(slot,name);channel_token[slot]=channel_hash(p+2);}pending=0;slot++;dirty=1;
 }break;
 case 2:if(pending==CONTACT&&n>=5&&!contacts_started){contact_expected=le32(p+1);contacts_started=1;deadline=ticks()+55;}break;
 case 3:if(pending==CONTACT&&contacts_started&&n>=132&&nc<CONTACTS){
  for(i=0;i<6;i++)contacts[nc].key[i]=p[1+i];
  contacts[nc].type=p[33];{char cn[33]={0};decode(cn,32,p+100,32);putcontact(nc,cn);}nc++;deadline=ticks()+55;
 }break;
 case 4:if(pending==CONTACT){pending=0;contacts_ok=contacts_started&&nc==contact_expected;dirty=1;}break;
 case 12:if(pending==BATTERY){pending=0;if(n>=3)battery=p[1]|((u16)p[2]<<8);dirty=1;}break;
 case 0x83:want_poll=1;break;
 case 8:case 0x11:off=p[0]==8?1:4;if(n>=off+7){ch=p[off];show_rx_channel(p+off+7,n-off-7,ch);}complete_poll();break;
 case 7:case 0x10:off=p[0]==7?1:4;if(n>=off+12){i=off+12+(p[off+7]==2?4:0);if(n>=i)show_rx_dm(p+i,n-i,p+off);}complete_poll();break;
 case 0x1b:complete_poll();break;
 case 10:if(pending==POLLING){pending=0;next_poll=ticks()+36;}break;
 case 0x82:if(ack_wait&&n>=5&&le32(p+1)==ack_code){ack_wait=0;log_line("DM: ACK recebido (entrega confirmada).",256,ack_key);say(T("ACK da mensagem privada recebido.","Private message ACK received."));}break;
 case 0:case 6:if(pending==SENDING&&(!dm_mode||(p[0]==6&&n>=10))){pending=0;accepted(p,n);}break;
 case 1:
  if(pending==STARTING){boot_retry();break;}
  if(pending==DEVICE){pending=0;stage=1;break;}
  if(pending==CHANNEL){pending=0;slot++;channel_errors=1;break;}
  if(pending==CONTACT||pending==BATTERY){pending=0;break;}
  if(pending){pending=0;send_queued=0;say(T("Comando recusado pelo radio. Texto preservado.","Radio rejected command. Draft kept."));if(loading){loading=0;online=0;}}
  break;
 case 9:if(pending==CLOCKING&&n>=5){
  stamp=le32(p+1);pending=0;cmd[0]=dm_mode?2:3;cmd[1]=0;cmd[2]=dm_mode?0:channel;
  for(i=0;i<4;i++)cmd[3+i]=(u8)(stamp>>(8*i));
  off=7;if(dm_mode){for(i=0;i<6;i++)cmd[7+i]=contacts[contact_sel].key[i];off=13;}
  i=encode(cmd+off,text_limit(),input);
  if(i<=text_limit()&&request(cmd,off+i,SENDING))say(T("A enviar...","Sending..."));else {send_queued=0;say(T("Envio falhou; texto preservado.","Send failed. Draft kept."));}
 }break;
 default:break;
 }
}
static void receive(u8 b){if(!online&&pending!=STARTING)return;last_rx=ticks();switch(phase){case 0:if(b==0x3e)phase=1;break;case 1:length=b;phase=2;break;case 2:length|=(u16)b<<8;pos=0;phase=length&&length<=MAX_FRAME?3:0;break;case 3:frame[pos++]=b;if(pos==length){phase=0;handle(frame,length);}break;}}
static int destination_ok(void){return dm_mode?contacts_ok&&contact_sel<nc&&contacts[contact_sel].type==1&&contact_match(contacts[contact_sel].key)==contact_sel:ready_channel(channel);}
static int locked(void){return pending==WRITE_CH||pending==CHECK_CH||send_queued||pending==SENDING||pending==CLOCKING;}
static void reply_cancel(void){reply_slot=HIST;mode=CHAT;say(T("Resposta cancelada; rascunho preservado.","Reply cancelled. Draft kept."));}
static void reply_move(int d){
 int i,step=d<0?-1:1,remaining=d<0?-d:d;unsigned slot;
 if(reply_slot>=HIST){i=count;step=-1;remaining=1;}
 else i=(reply_slot+HIST-first)%HIST;
 while(remaining){
  i+=step;if(i<0||i>=(int)count)break;
  slot=(first+i)%HIST;if(reply_tags[slot]&&visible(slot)){reply_slot=slot;remaining--; }
 }
 if(reply_slot>=HIST)say(T("Sem mensagem valida. Setas ou ESC.","No eligible message. Arrows or ESC."));else say(T("ENTER/R prepara resposta; ESC cancela.","ENTER/R prepares reply. ESC cancels."));
 dirty=1;
}
static void reply_begin(void){
 if(locked()){say(T("Aguarde o envio.","Waiting for send."));return;}
 reply_slot=HIST;mode=REPLY;reply_move(-1);
}
static int reply_apply(void){
 unsigned tag,ch,i,j,n,ml;char sender[33],name[33],pref[41],m[37],candidate[MAX_TEXT+1];const char*p;
 if(reply_slot>=HIST||!reply_tags[reply_slot]||!visible(reply_slot)){say(T("Mensagem ja nao disponivel. Use as setas.","Message expired. Use arrows."));return 0;}
 if(!online||loading||locked()){say(T("Radio ainda nao disponivel.","Radio not ready."));return 0;}
 tag=reply_tags[reply_slot];
 if(tag>=257){
  i=tag-257;
  if(!contacts_ok||i>=nc||contacts[i].type!=1||contact_match(contacts[i].key)!=(int)i){say(T("Contacto indisponivel.","Contact unavailable."));return 0;}
  if(editlen&&(!dm_mode||contact_sel!=i)){say(T("Outro destino: ESC e Ctrl-U para limpar rascunho.","Different destination. ESC then Ctrl-U to clear draft."));return 0;}
  dm_mode=1;contact_sel=i;scroll=0;reply_cancel();say(T("Privada preparada; escreva e prima ENTER.","Private reply ready. Type and press ENTER."));return 1;
 }
 ch=tag-1;
 if(!ready_channel(ch)){say(T("Canal indisponivel.","Channel unavailable."));return 0;}
 if(editlen&&(dm_mode||channel!=ch)){say(T("Outro destino: ESC e Ctrl-U para limpar rascunho.","Different destination. ESC then Ctrl-U to clear draft."));return 0;}
 chname(name,ch);prefix(pref,name);n=slen(pref);p=history[reply_slot];
 if(slen(p)<n||!same((const u8*)p,(const u8*)pref,n)){say(T("Canal da mensagem mudou.","Channel changed."));return 0;}
 p+=n;
 for(i=0;i<32&&p[i]&&!(p[i]==':'&&p[i+1]==' ');i++)sender[i]=p[i];
 sender[i]=0;
 if(p[i]!=':'||p[i+1]!=' '||!valid_sender(sender)){say(T("Emissor sem nome valido.","Invalid sender name."));return 0;}
 copy(m,"@[",36);add(m,sender,36);add(m,"]",36);ml=slen(m);
 j=editlen>=ml&&same((const u8*)input,(const u8*)m,ml)&&(input[ml]==0||input[ml]==' ');
 if(j&&input[ml]==' ')copy(candidate,input,MAX_TEXT);
 else {
  n=j?0:editlen;
  if(ml+1+n>MAX_TEXT){say(T("Mencao excede limite; reduza rascunho.","Mention too long. Shorten draft."));return 0;}
  copy(candidate,m,MAX_TEXT);add(candidate," ",MAX_TEXT);if(n)add(candidate,input,MAX_TEXT);
 }
 if(encode(0,channel_limit(),candidate)>channel_limit()){say(T("Mencao excede limite UTF-8; reduza rascunho.","Mention exceeds UTF-8 limit. Shorten draft."));return 0;}
 copy(input,candidate,MAX_TEXT);editlen=slen(input);channel=ch;unread[ch]=0;dm_mode=0;scroll=0;reply_cancel();say(T("Mencao inserida; escreva e prima ENTER.","Mention added. Type and press ENTER."));return 1;
}
static void send_text(void){
 if(!editlen)return;
 if(!destination_ok()){say(T("Destino nao confirmado. F1/F4; F5 actualiza.","Unconfirmed destination. F1/F4 or refresh with F5."));return;}
 if(encode(0,text_limit(),input)>text_limit()){say(T("Texto excede o limite UTF-8.","Text exceeds UTF-8 limit."));return;}
 if(demo){message(T("EU (demo): ","ME (demo): "),input,dm_mode?256:channel+1,dm_mode?contacts[contact_sel].key:0);editlen=0;input[0]=0;return;}
 if(!online||loading){say(T("Radio ainda nao disponivel.","Radio not ready."));return;}
 if(dm_mode&&ack_wait){say(T("ACK pendente; aguarde o prazo.","ACK pending. Please wait."));return;}
 if(pending&&pending!=POLLING){say(T("Radio ocupado. Tente ENTER novamente.","Radio busy. Press ENTER again."));return;}
 send_queued=1;say(T("A enviar assim que a UART estiver livre...","Sending when UART is free..."));
}
static void service(void){static const u8 clock=5;if(!online||pending)return;if(loading){sync_next();return;}if(send_queued){send_queued=0;if(request(&clock,1,CLOCKING))say(T("A pedir hora ao radio...","Requesting radio time..."));return;}if(want_poll||elapsed(ticks(),next_poll))poll();}
static void timeout(void){
 if(pending==WRITE_CH||pending==CHECK_CH)wipe();
 if(pending==BOOT_WAIT){boot_send();return;}
 if(pending==STARTING){boot_retry();return;}
 /* No retry of a message after a timeout; delivery may be unknown. */
 if(pending==DEVICE)say(T("Sem DEVICE_INFO. F5 para religar.","No DEVICE_INFO. F5 to reconnect."));
 else if(pending==CHANNEL)say(T("Sem CHANNEL_INFO. F5 para religar.","No CHANNEL_INFO. F5 to reconnect."));
 else if(pending==CONTACT)say(T("Sem resposta de contactos. F5 para religar.","No contact response. F5 to reconnect."));
 else if(pending==BATTERY)say(T("Sem resposta de bateria. F5 para religar.","No battery response. F5 to reconnect."));
 else say(T("Sem resposta. F5 para religar; texto preservado.","Timeout. F5 to reconnect. Draft kept."));
 loading=0;online=0;pending=0;send_queued=0;phase=0;
}
static void rx_overflow(u8 bits){
 if(pending==WRITE_CH||pending==CHECK_CH)wipe();
 char s[]="Perda UART (LSR 00h). F5 para religar.";
 phase=0;
 if(pending==BOOT_WAIT)return; /* Discard boot chatter/framing errors. */
 if(loading&&boot_attempts<3){boot_retry();return;}
 pending=0;online=0;loading=0;send_queued=0;
 s[16]=hex[bits>>4];s[17]=hex[bits&15];say(s);
}
static void demo_start(void){
 static const u8 sample[]="Estacao: Ol\xc3\xa1! Amanh\xc3\xa3 h\xc3\xa1 comunica\xc3\xa7\xc3\xa3o.";
 static const u8 retro[]="Jose: Teste no canal Retro";
 static const u8 private_msg[]="Ola, responde-me!";
 unsigned i;
 demo=1;online=1;max_channels=3;channel_set(0,"Public");channel_set(1,"#Retro");channel_set(2,"#Portugal");
 copy(node,"MeshSter DEMO",32);contacts_ok=1;nc=1;contacts[0].type=1;
 for(i=0;i<6;i++)contacts[0].key[i]=i==0?1:0;
 {char cn[33]="Retro PC";putcontact(0,cn);}line("Modo DEMO: nenhuma emissao RF.");
 show_rx_channel(sample,sizeof sample-1,0);show_rx_channel(retro,sizeof retro-1,1);
 show_rx_dm(private_msg,sizeof private_msg-1,contacts[0].key);
 line("CP850: \xa0 \x82 \xa1 \xa2 \xa3 \xc6 \xe4 \x87 \xc7 \xe5 \x80");say(T("DEMO - F1/F4 para escolher destino.","DEMO - F1/F4 to choose destination."));
}
#ifndef HOST_TEST
static void capture(void);
#endif
static char saved[65][81];static unsigned savedn,back;
static void loadlog(int manual){
 char path[13],buf[256];unsigned i,n=0,j=0;int h,r;
 savedn=back=prior=0;cached[0]=0;
 if(demo||!destination_ok()){if(manual)say(T("Sem arquivo.","No archive."));return;}
 filename(path,dm_mode?256:channel+1,dm_mode?contacts[contact_sel].key:0);
 h=io(0x3d00,0,0,path);if(h<0){if(manual)say(T("Sem arquivo.","No archive."));return;}
 if(!tailpos(h)){io(0x3e00,h,0,0);logerr=2;dirty=1;return;}
 savedn=back=0;
 while((r=io(0x3f00,h,sizeof buf,buf))>0){
#ifndef HOST_TEST
 capture();
#endif
 for(i=0;i<(unsigned)r;i++){u8 c=buf[i];if(c==10){saved[n%65][j]=0;n++;j=0;continue;}
 if(c>=32&&j<80)saved[n%65][j++]=c;}}
 if(io(0x3e00,h,0,0)<0||r<0){logerr=5;dirty=1;return;}
 if(!n){if(manual)say(T("Arquivo vazio.","Empty archive."));return;}
 savedn=n;if(manual)mode=ARCHIVE;dirty=1;
}
static void readlog(void){loadlog(1);}
static void restore(void){
 char path[13];unsigned i,k,skip=0;
 if(demo||loading||!identified||!destination_ok()){prior=0;cached[0]=0;return;}
 filename(path,dm_mode?256:channel+1,dm_mode?contacts[contact_sel].key:0);
 if(eqfold(path,cached))return;
 loadlog(0);copy(cached,path,12);
 /* Only remove the suffix already represented by successfully logged live rows. */
 for(i=count;i&&skip<savedn&&skip<HIST;i--){
  k=(first+i-1)%HIST;
  if(!logged[k]||!visible(k))continue;
  if(!same((const u8*)history[k],(const u8*)saved[(savedn-1-skip)%65],slen(history[k])+1))break;
  skip++;
 }
 prior=(savedn>HIST?HIST:savedn)-skip;
 back=skip;
}
static unsigned chatrows(u8*rows){
 unsigned total=0,i,k;
 if(mode==CHAT){
  restore();
  for(i=0;i<prior;i++)rows[total++]=HIST+(savedn-back-prior+i)%65;
 }
 for(i=0;i<count;i++){k=(first+i)%HIST;if(visible(k))rows[total++]=k;}
 return total;
}
static const char*rowtext(unsigned id){return id<HIST?history[id]:saved[id-HIST];}
static void togglelog(void){
 char path[13];int h;dirty=1;logerr=0;
 if(demo){say(T("DEMO sem gravacao.","DEMO cannot log."));return;}
 if(!logging&&destination_ok()&&identified){
 filename(path,dm_mode?256:channel+1,dm_mode?contacts[contact_sel].key:0);
 h=openlog(path);if(h<0)return;
 if(io(0x3e00,h,0,0)<0){logerr=4;return;}}
 logging^=1;settings(1);
 say(logging?T("Gravacao activa para novas mensagens.","Logging new messages."):T("Gravacao desligada.","Logging disabled."));
}
#ifndef HOST_TEST
static u8 ring[2048];static unsigned wr,rd;static u8 overflow;
static void capture(void){unsigned j;u8 b;for(j=0;port&&j<32;j++){b=in(port+5);if(b&0x1e)overflow|=b&0x1e;if(!(b&1))break;b=in(port);if(wr-rd<sizeof ring){ring[wr&2047]=b;wr++;}else overflow|=0x80;}}
static void paint(unsigned y,const char*s,u8 a){
 static u8 shadow[2000],colors[25];unsigned i=0;u8 c,change=colors[y]!=a;
 while(i<80){c=*s?(u8)*s++:' ';if(change||shadow[80*y+i]!=c){shadow[80*y+i]=c;cell(y,i,c,a);}if(!(i&7))capture();i++;}colors[y]=a;
}
static void destname(char*d){if(dm_mode&&contact_sel<nc){copy(d,"DM ",40);add(d,getcontact(contact_sel),40);}else chname(d,channel);}
static unsigned list_count(void){return mode==CH_LIST?max_channels:nc;}
static int available(unsigned i){if(mode==CH_LIST)return !loading&&ready_channel(i);return !loading&&contacts_ok&&i<nc&&contacts[i].type==1&&contact_match(contacts[i].key)==(int)i;}
static unsigned first_available(void){unsigned i;for(i=0;i<list_count();i++)if(available(i))return i;return 0;}
static void render(void){
 unsigned i,k,base,end,total;u8 rows[2*HIST];char head[81],prompt[81],tmp[41],s[81];u8 a=attr[theme],hi=a|8,inv=a<<4;
 copy(head," MeshTerm4DOS 0.4.2-beta | COM",80);number(head,com,80);add(head," ",80);number(head,baud,80);add(head," | ",80);add(head,demo?"DEMO":online?node:"OFFLINE",80);
 if(!demo)add(head,logging?" | LOG ON":" | LOG OFF",80);
 paint(0,head,inv);paint(1,"--------------------------------------------------------------------------------",a);
 {static u8 previous=255;if(previous!=mode){for(i=2;i<=20;i++)paint(i,"",a);previous=mode;}}
 if(mode==CHAT||mode==REPLY||mode==ACTIVITY){
  total=chatrows(rows);
  if(scroll>=total)scroll=total?total-1:0;
  end=total>scroll?total-scroll:0;base=end>ROWS?end-ROWS:0;
  if(mode==REPLY){
   end=total;base=total>ROWS?total-ROWS:0;
   if(reply_slot<HIST){for(k=0;k<total&&rows[k]!=reply_slot;k++){}if(k<base)base=k;}
   end=base+ROWS<total?base+ROWS:total;
  }
  for(i=0;i<ROWS;i++)paint(2+i,base+i<end?rowtext(rows[base+i]):"",
    mode==REPLY&&base+i<end&&rows[base+i]==reply_slot?inv:a);
  if(mode==CHAT){
  destname(tmp);copy(s,T("Destino: ","To: "),80);add(s,tmp,80);add(s," | UTF-8 ",80);number(s,encode(0,999,input),80);add(s,"/",80);number(s,text_limit(),80);
  if(scroll)add(s,T(" | HISTORICO"," | HISTORY"),80);
  if(mode==CHAT&&!dm_mode)unread[channel]=0;
  total=0;for(i=0;i<max_channels;i++)total+=unread[i];
  if(total){add(s,T(" | Novas: "," | New: "),80);number(s,total,80);}
  paint(21,s,hi);
  prompt[0]='>';prompt[1]=' ';k=editlen>76?editlen-76:0;for(i=0;i<editlen-k;i++)prompt[i+2]=input[i+k];prompt[i+2]='_';prompt[i+3]=0;paint(22,prompt,hi);
  }else if(mode==ACTIVITY){paint(21,T(" ACTIVIDADE COMPLETA (somente leitura)"," ALL ACTIVITY (read only)"),hi);paint(22,T(" PgUp/PgDn: navegar | ESC: voltar ao canal"," PgUp/PgDn: scroll | ESC: back"),hi);}
  else if(mode==REPLY){paint(21,T(" RESPOSTA: setas/PgUp/PgDn para escolher mensagem"," REPLY: arrows/PgUp/PgDn to choose message"),hi);paint(22,T(" ENTER/R: preparar resposta  |  F7/ESC: cancelar"," ENTER/R: prepare reply | F7/ESC: cancel"),hi);}
 }else if(mode==ARCHIVE){
  end=savedn-back;base=end>ROWS?end-ROWS:0;
  if(savedn>64&&base<savedn-64)base=savedn-64;
  for(i=0;i<ROWS;i++)paint(i+2,base+i<end?saved[(base+i)%65]:"",a);
  paint(21,T(" ARQUIVO | ultimas 64 linhas"," ARCHIVE | latest 64 lines"),hi);paint(22," PgUp/PgDn | ESC",hi);
 }else if(mode==NEWNAME||mode==NEWKEY||mode==CONFIRM){
  copy(s,T(" Canal "," Channel "),80);number(s,cfgslot,80);add(s,"  ",80);add(s,cname,80);paint(3,s,hi);
  paint(5,mode==NEWNAME?T("Nome (1-31 bytes UTF-8)","Name (1-31 UTF-8 bytes)"):mode==NEWKEY?T("Chave de 32 digitos hexadecimais","32 hex digits for secret"):T("Gravar no radio? S confirma e substitui o canal.","Write to radio? Y confirms and replaces channel."),hi);
  s[0]=0;if(mode==NEWKEY){for(i=0;i<slen(secret);i++)s[i]='*';s[i]=0;}paint(7,s,a);
  paint(21," ENTER / ESC",hi);paint(22,"",a);
 }else if(mode==CH_LIST||mode==DM_LIST){
  paint(20,mode==CH_LIST?T(" C: criar/alterar canal"," C: create/edit channel"):"",a);paint(2,mode==CH_LIST?T(" CANAIS DO RADIO (ENTER selecciona)"," RADIO CHANNELS (ENTER selects)"):T(" CONTACTOS COMPANION (ENTER selecciona)"," COMPANION CONTACTS (ENTER selects)"),hi);
  base=list_sel>16?list_sel-16:0;
  for(i=base;i<list_count()&&i<base+17;i++){
   s[0]=0;number(s,i,80);add(s,"  ",80);
   if(mode==CH_LIST){if(ready_channel(i)){channel_get(i,tmp);add(s,tmp,80);}else add(s,known[i]?T("(vazio)","(empty)"):T("(nao lido)","(unread)"),80);if(unread[i]){add(s,"  +",80);number(s,unread[i],80);}}
   else{add(s,getcontact(i),80);add(s,"  ",80);keyhex(tmp,contacts[i].key);add(s,tmp,80);if(!available(i))add(s,T("  (indisponivel)","  (unavailable)"),80);}
   paint(3+i-base,s,i==list_sel?inv:a);
  }
  for(k=3+i-base;k<=19;k++)paint(k,"",a);
  paint(21,T(" Setas: escolher | ENTER: confirmar | ESC: voltar"," Arrows: select | ENTER: confirm | ESC: back"),hi);paint(22,"",a);
 }else if(mode==INFO){
  paint(2,T(" INFORMACAO DO RADIO (leitura apenas)"," RADIO INFO (read only)"),hi);
  copy(s,T(" Nome: "," Name: "),80);add(s,node,80);paint(4,s,a);
  copy(s,T(" Versao protocolo: "," Protocol version: "),80);number(s,fw,80);paint(5,s,a);
  copy(s,T(" Frequencia (kHz): "," Frequency (kHz): "),80);number(s,freq,80);paint(6,s,a);
  copy(s,T(" Largura banda (Hz): "," Bandwidth (Hz): "),80);number(s,bw,80);paint(7,s,a);
  copy(s," SF: ",80);number(s,sf,80);add(s,"  CR: ",80);number(s,cr,80);add(s,T("  Potencia dBm: ","  Power dBm: "),80);number(s,power,80);paint(8,s,a);
  copy(s,T(" Bateria: "," Battery: "),80);if(battery){number(s,battery,80);add(s," mV",80);}else add(s,"n/d",80);paint(9,s,a);
  copy(s,T(" Slots de canal: "," Channel slots: "),80);number(s,max_channels,80);paint(10,s,a);
  copy(s,T(" Contactos lidos: "," Contacts read: "),80);number(s,nc,80);if(!contacts_ok)add(s,T(" (lista incompleta)"," (partial list)"),80);paint(11,s,a);
  paint(13,T(" F5 actualiza | Nenhuma configuracao RF alterada."," F5 refresh | RF configuration unchanged."),hi);paint(21,T(" ESC: voltar"," ESC: back"),hi);paint(22,"",a);
 }else if(mode==FILTERS){
  copy(s,T(" FILTROS LOCAIS | Bloqueadas: "," LOCAL FILTERS | Blocked: "),80);number(s,blocked,80);paint(2,s,hi);
  for(i=0;i<rule_count;i++){copy(s,rules[i].enabled?"[X] ":"[ ] ",80);add(s,rules[i].kind==1?T("Emissor: ","Sender: "):T("Conteudo: ","Content: "),80);add(s,rules[i].value,80);paint(i+4,s,i==selection?inv:a);}
  for(;i<RULES;i++)paint(i+4,"",a);
  paint(15,T(" B: novo emissor exacto   C: novo trecho de texto"," B: exact sender   C: text fragment"),a);
  paint(16,T(" Setas: regra   ESPACO: activar/desactivar   D: apagar"," Arrows: rule   SPACE: toggle   D: delete"),a);
  paint(17,T(" Aplicam-se apenas a novas recepcoes. Nao alteram o radio."," New incoming messages only. Radio unchanged."),a);
  paint(21,T(" ESC: voltar"," ESC: back"),hi);paint(22,"",a);
 }else if(mode==FILTER_EDIT){
  paint(2,rule_type==1?T(" NOVO FILTRO DE EMISSOR"," NEW SENDER FILTER"):T(" NOVO FILTRO DE CONTEUDO"," NEW CONTENT FILTER"),hi);
  paint(4,T(" ENTER: adicionar | ESC: cancelar | Ctrl-U: limpar"," ENTER: add | ESC: cancel | Ctrl-U: clear"),a);
  paint(21,T(" Texto CP850; ignora maiusculas/minusculas."," CP850 text, case insensitive."),hi);copy(s,"> ",80);add(s,rule_input,80);paint(22,s,hi);
 }else if(mode==HELP){
  paint(2,T(" AJUDA | DOS real, 386+ | CP850"," HELP | Real mode DOS, 386+ | CP850"),hi);
  paint(4,T(" F1 Canais              F4 Contactos / mensagem privada"," F1 Channels             F4 Contacts / private message"),a);
  paint(5,T(" F2/F3 Canal anterior/seguinte (tambem setas E/D)"," F2/F3 Previous/next channel (also left/right arrows)"),a);
  paint(6,T(" F5 Actualizar radio    F6 Cor ambar/verde/branco"," F5 Refresh radio        F6 Amber/green/white"),a);
  paint(7,T(" F7 Responder           F8 Filtros"," F7 Reply                F8 Filters"),a);
  paint(8,T(" PgUp/PgDn Historico    Ctrl-U Limpar rascunho"," PgUp/PgDn History       Ctrl-U Clear draft"),a);
  paint(9,T(" ENTER Enviar           ESC / F10 Sair"," ENTER Send              ESC / F10 Quit"),a);
  paint(12,T(" UART 8N1: MESHTERM 1 115200 ou MESHTERM 1 19200"," UART 8N1: MESHTERM 1 115200 or MESHTERM 1 19200"),a);paint(14,T(" I: informacao do radio | A: actividade completa (leitura)"," I: radio info | A: all activity (read only)"),hi);
  paint(21,T(" ESC: voltar"," ESC: back"),hi);paint(22,"",a);
  paint(15,T(" L: idioma    B: som    G: gravar historico em texto"," L: language    B: beep    G: plain text history"),hi);
  copy(s,english?" EN":" PT",80);add(s,bell?"  B: ON":"  B: OFF",80);add(s,logging?"  G: ON":"  G: OFF",80);
  if(destination_ok()&&!demo){char path[13];filename(path,dm_mode?256:channel+1,dm_mode?contacts[contact_sel].key:0);add(s,"  ",80);add(s,path,80);}add(s,T("  Linhas gravadas: ","  Lines saved: "),80);number(s,written,80);paint(16,s,a);paint(17,T(" H: ver arquivo da conversa"," H: view conversation archive"),hi);
 }else if(mode==QUIT){paint(9,T(" Sair do MeshTerm? (S/N) [N]"," Quit MeshTerm? (Y/N) [N]"),hi);paint(21,T(" N ou ESC: continuar | S: sair"," N or ESC: continue | Y: quit"),hi);paint(22,"",a);}
 paint(23,logerr==1?"LOG: abrir/criar / open-create error":logerr==2?"LOG: erro de posicao / seek error":logerr==3?"LOG: erro de escrita / write error":logerr==4?"LOG: erro de fecho / close error":logerr==5?"LOG: erro de leitura / read error":diskerr?"MESHTERM.CFG: erro / error":status,hi);
 paint(24,T(" F1 CANAIS F2/3 -/+ F4 DM F5 LIGAR F6 COR F7 RESP F8 FILT F9 AJUDA F10 SAIR"," F1 CHANNELS F2/3 -/+ F4 DM F5 LINK F6 COLOR F7 REPLY F8 FILTER F9 HELP F10 QUIT"),inv);
 dirty=0;
}
static int uart(void){u16 p=(u16)segbyte(0x40,2*(com-1))|((u16)segbyte(0x40,2*(com-1)+1)<<8);u16 div=115200/baud;if(!p)return 0;port=p;out(p+3,3);out(p+1,0);out(p+3,0x83);out(p,div&255);out(p+1,div>>8);out(p+3,3);out(p+2,0xc7);/* Do not write MCR (DTR/RTS). */return 1;}
static int parse_args(void){
 unsigned i=0,j,n=segbyte(psp,0x80),port_set=0,baud_set=0;char tok[16];u8 c;u32 b;
 while(i<n){c=segbyte(psp,0x81+i);if(c==' '||c==9){i++;continue;}j=0;while(i<n){c=segbyte(psp,0x81+i);if(c==' '||c==9)break;if(j>=15)return 0;tok[j++]=c;i++;}tok[j]=0;
  if(eqfold(tok,"demo")){demo=1;continue;}
  if(eqfold(tok,"bios")){bios_keyboard=1;continue;}
  if(j==1&&tok[0]>='1'&&tok[0]<='4'&&!port_set){com=tok[0]-'0';port_set=1;continue;}
  b=0;for(j=0;tok[j]>='0'&&tok[j]<='9'&&b<=115200;j++)b=b*10+tok[j]-'0';
  if(tok[j]||baud_set)return 0;
  if(b!=115200&&b!=57600&&b!=38400&&b!=19200&&b!=9600&&b!=4800)return 0;
  baud=b;baud_set=1;
 }return 1;
}

static void change_channel(int delta){
 unsigned j;int ch=channel;
 if(loading){say(T("Aguarde a leitura do radio.","Waiting for radio data."));return;}
 if(editlen||locked()){say(T("Limpe o rascunho com Ctrl-U antes de mudar destino.","Clear draft with Ctrl-U before switching."));return;}
 for(j=0;j<max_channels;j++){ch+=delta;if(ch<0)ch=max_channels-1;if(ch>=max_channels)ch=0;if(ready_channel(ch)){channel=ch;dm_mode=0;scroll=0;unread[ch]=0;dirty=1;return;}}
 say(T("Nenhum canal confirmado.","No confirmed channel."));
}
static void open_list(u8 m){if(loading){say(T("Aguarde a leitura do radio.","Waiting for radio data."));return;}if(locked()||editlen){say(T("Limpe o rascunho com Ctrl-U antes de mudar destino.","Clear draft with Ctrl-U before switching."));return;}mode=m;list_sel=first_available();dirty=1;}
static void navigate_list(int d){int i=list_sel+d;if(i>=0&&i<(int)list_count()){list_sel=i;dirty=1;}}
static void set_mode(u8 m){mode=m;dirty=1;}
int main(void){
 unsigned i;u8 c,scan;u16 k;u32 now;
 settings(0);
 if(!parse_args()){/* DOS standard output before switching screen */
  static const char usage[]="Usage: MESHTERM [1-4] [4800|9600|19200|38400|57600|115200] or DEMO\r\n$";
  u16 ax=0x0900;__asm__ volatile("int $0x21":"+a"(ax):"d"(usage):"cc","memory");return 1;
 }
 screen_enter();
 line("MeshTerm4DOS - Companion serial / 386+ / DOS real mode");
 if(demo)demo_start();else if(uart())start();else say(T("COM inexistente no BIOS. Experimente outra COM ou DEMO.","COM port missing in BIOS. Try another port or DEMO."));
 for(;;){
  now=ticks();
  if(port){capture();if(overflow){u8 errors=overflow;rd=wr;overflow=0;rx_overflow(errors);}
   for(i=0;i<2048&&rd!=wr;i++){receive(ring[rd&2047]);rd++;}
   if(phase&&elapsed(now,last_rx+18))phase=0;
   if(pending&&elapsed(now,deadline))timeout();
   service();
  }
  if(ack_wait&&elapsed(now,ack_deadline)){ack_wait=0;say(T("DM: sem ACK dentro do prazo; entrega desconhecida.","DM: ACK timed out. Delivery unknown."));}
  if(dirty)render();
  k=key();if(!k)continue;c=k&255;scan=k>>8;
  if(mode==NEWNAME||mode==NEWKEY||mode==CONFIRM){
   char*v=mode==NEWNAME?cname:secret;unsigned len=slen(v);dirty=1;
   if(c==27){wipe();mode=CHAT;continue;}
   if(mode==CONFIRM){if(c==(english?'y':'s')||c==(english?'Y':'S'))configure();continue;}
   if(c==8&&len)v[len-1]=0;
   else if(c==13){if(mode==NEWNAME&&len&&encode(0,31,cname)<=31)mode=NEWKEY;
   else if(mode==NEWKEY&&makecfg())mode=CONFIRM;else say(T("Dados invalidos.","Invalid input."));}
   else if(c>=32&&c!=127&&len<32){v[len]=c;v[len+1]=0;}
   continue;
  }
  if(mode==CH_LIST&&(c=='c'||c=='C')){
   if(!demo&&online&&!loading&&list_sel&&known[list_sel]&&!locked()&&!ack_wait){
    wipe();cfgslot=list_sel;if(ready_channel(list_sel))channel_get(list_sel,cname);set_mode(NEWNAME);
   }else say(T("Slot protegido ou indisponivel.","Protected or unavailable slot."));continue;}
  if(mode==ARCHIVE){
   unsigned limit=savedn>64?64:savedn;
   if(c==27)set_mode(CHAT);
   if(scan==73||scan==72){back+=scan==73?ROWS:1;if(back+ROWS>limit)back=limit>ROWS?limit-ROWS:0;}
   if(scan==81||scan==80){unsigned d=scan==81?ROWS:1;back=back>d?back-d:0;}dirty=1;continue;}
  if(mode==HELP&&(c=='h'||c=='H')){readlog();continue;}
  if(mode==HELP){if(c=='l'||c=='L')english^=1;if(c=='b'||c=='B')bell^=1;if(c=='g'||c=='G')togglelog();dirty=1;}
  if(!c){
   if(scan==68){set_mode(QUIT);continue;}
   if(mode==REPLY){
    if(scan==65)reply_cancel();
    else if(scan==72)reply_move(-1);else if(scan==80)reply_move(1);
    else if(scan==73)reply_move(-5);else if(scan==81)reply_move(5);
    continue;
   }
   if(mode==CH_LIST||mode==DM_LIST){if(scan==72)navigate_list(-1);else if(scan==80)navigate_list(1);else if(scan==73)navigate_list(-17);else if(scan==81)navigate_list(17);continue;}
   if(mode==FILTERS){if(scan==72&&selection){selection--;dirty=1;}if(scan==80&&selection+1<rule_count){selection++;dirty=1;}
   continue;}
   if(mode==ACTIVITY){if(scan==72||scan==73){i=scan==72?1:ROWS;if(scroll+i<count)scroll+=i;else if(count)scroll=count-1;dirty=1;}else if(scan==80||scan==81){i=scan==80?1:ROWS;scroll=scroll>i?scroll-i:0;dirty=1;}continue;}
   if(mode!=CHAT&&mode!=INFO)continue;
   switch(scan){
   case 59:if(mode==CHAT)open_list(CH_LIST);break;
   case 62:if(mode==CHAT)open_list(DM_LIST);break;
   case 63:if(port){if(locked()||loading||pending){say(T("Aguarde a operacao em curso.","Operation in progress."));}else if(editlen){say(T("Ctrl-U limpa o rascunho antes de religar.","Clear draft with Ctrl-U before reconnecting."));}else{rd=wr;overflow=0;start();}}break;
   case 64:theme=(theme+1)%3;dirty=1;break;
   case 65:if(mode==CHAT)reply_begin();else set_mode(CHAT);break;
   case 66:set_mode(FILTERS);break;
   case 67:set_mode(HELP);break;
   case 75:case 60:if(mode==CHAT)change_channel(-1);break;
   case 77:case 61:if(mode==CHAT)change_channel(1);break;
   case 72:case 73:if(mode==CHAT){i=scan==72?1:ROWS;if(scroll+i<visible_count())scroll+=i;else{unsigned n=visible_count();scroll=n?n-1:0;}dirty=1;}break;
   case 80:case 81:if(mode==CHAT){i=scan==80?1:ROWS;scroll=scroll>i?scroll-i:0;dirty=1;}break;
   }continue;
  }
  if(mode==REPLY){if(c==27)reply_cancel();else if(c==13||c=='r'||c=='R')reply_apply();continue;}
  if(mode==HELP&&(c=='i'||c=='I')){set_mode(INFO);continue;}
  if(mode==HELP&&(c=='a'||c=='A')){scroll=0;set_mode(ACTIVITY);continue;}
  if(mode==ACTIVITY){if(c==27){scroll=0;set_mode(CHAT);}continue;}
  if(mode==QUIT){if(c=='s'||c=='S'||c=='y'||c=='Y'){if(!locked())break;say(T("Envio em curso; aguarde.","Sending. Please wait."));}if(c==27||c=='n'||c=='N'||c==13)set_mode(CHAT);continue;}
  if(mode==CH_LIST||mode==DM_LIST){if(c==27)set_mode(CHAT);else if(c==13){if(available(list_sel)){if(mode==CH_LIST){dm_mode=0;channel=list_sel;unread[channel]=0;}else{dm_mode=1;contact_sel=list_sel;}scroll=0;set_mode(CHAT);}else say(T("Destino nao disponivel.","Destination unavailable."));}continue;}
  if(mode==FILTERS){if(c==27)set_mode(CHAT);else if((c=='b'||c=='B'||c=='c'||c=='C')&&rule_count<RULES){rule_type=(c=='b'||c=='B')?1:2;rule_len=0;rule_input[0]=0;set_mode(FILTER_EDIT);}
   else if(c==' '&&selection<rule_count){rules[selection].enabled^=1;dirty=1;}
   else if((c=='d'||c=='D')&&selection<rule_count){for(i=selection;i+1<rule_count;i++)rules[i]=rules[i+1];rule_count--;if(selection&&selection>=rule_count)selection--;dirty=1;}
   continue;}
  if(mode==FILTER_EDIT){if(c==27)set_mode(FILTERS);else if(c==13&&rule_len){rules[rule_count].kind=rule_type;rules[rule_count].enabled=1;rules[rule_count].hits=0;copy(rules[rule_count].value,rule_input,80);selection=rule_count++;set_mode(FILTERS);}
   else if(c==8&&rule_len){rule_input[--rule_len]=0;dirty=1;}else if(c==21){rule_len=0;rule_input[0]=0;dirty=1;}else if(c>=32&&c!=127&&rule_len<80){rule_input[rule_len++]=c;rule_input[rule_len]=0;dirty=1;}
   continue;}
  if(mode!=CHAT){if(c==27)set_mode(CHAT);continue;}
  if(c==27){set_mode(QUIT);continue;}if(locked())continue;
  if(c==13)send_text();else if(c==8&&editlen){input[--editlen]=0;dirty=1;}else if(c==21){editlen=0;input[0]=0;dirty=1;}
  else if(c>=32&&c!=127&&editlen<MAX_TEXT){input[editlen]=c;input[editlen+1]=0;if(encode(0,text_limit(),input)<=text_limit()){editlen++;dirty=1;
   if(demo){char diag[]="Key code (DOS): 0x00 (CP850)";diag[18]=hex[c>>4];diag[19]=hex[c&15];say(diag);}
  }else{input[editlen]=0;say(T("Limite de bytes UTF-8 atingido.","UTF-8 byte limit reached."));}}
 }
 if(port)out(port+1,0);
 if(!demo)settings(1);
 screen_leave();
 if(diskerr||logerr){u16 ax=0x0900;__asm__ volatile("int $0x21":"+a"(ax):"d"("Disk error / Erro de disco!\r\n$"):"cc","memory");return 2;}return 0;
}
#endif
