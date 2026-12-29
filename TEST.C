#include <stdlib.h>
#define HOST_TEST
#include "MESH.C"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void incoming(const u8*p,unsigned n){unsigned i;receive(0x3e);receive(n&255);receive(n>>8);for(i=0;i<n;i++)receive(p[i]);}
static void expect_cmd(u8 cmd,unsigned n){assert(wire_n==n+3&&wire[0]==0x3c&&wire[1]==(n&255)&&wire[2]==(n>>8)&&wire[3]==cmd);}
static void step(u8 cmd,unsigned n){wire_n=0;service();expect_cmd(cmd,n);}
static void channel_reply(unsigned i,const char*name){u8 b[50]={18};b[1]=i;memcpy(b+2,name,strlen(name));memset(b+34,0x55,16);incoming(b,sizeof b);}
int main(void){
 assert(english==1);
 u8 info[70]={5},dev[]={13,3,10,3},err[]={1},clock[]={9,0x78,0x56,0x34,0x12},ok[]={0},
  cs[]={2,2,0,0,0},contact[148]={3},ce[]={4,0,0,0,0},bat[]={12,0x74,0x0e},
  msg[128]={8,0,1,0,1,2,3,4},v3[128]={0x11,1,0,0,2,0,0,1,2,3,4},
  dm[]={7,1,2,3,4,5,6,0,0,1,2,3,4,'O',0xc3,0xa1},
  done[]={10},sent[]={6,0,1,2,3,4,0x10,0x27,0,0},ack[]={0x82,1,2,3,4},badack[]={0x82,2,2,3,4};
 const char *pt="Ol\xc3\xa1, amanh\xc3\xa3 h\xc3\xa1 comunica\xc3\xa7\xc3\xa3o e a\xc3\xa7\xc3\xb5" "es.";
 const char *dospt="Ol\xa0, amanh\xc6 h\xa0 comunica\x87\xc6o e a\x87\xe4" "es.";
 char native[161],single[2]={0};u8 encoded[512];unsigned i,n;
 /* DOS input stream and enhanced BIOS fallback: no high-byte loss. */
 {
  u8 ext=0;u16 k;
  for(i=1;i<256;i++){
   k=console_event(&ext,1,(u8)i);
   assert(k==i&&!ext);
   assert(console_event(&ext,0,(u8)i)==0&&!ext);
  }
  assert(console_event(&ext,1,0)==0&&ext);
  assert(console_event(&ext,0,0)==0&&ext);
  assert(console_event(&ext,1,0x3b)==0x3b00&&!ext);
  assert(console_event(&ext,1,0)==0&&ext);
  assert(console_event(&ext,1,0x48)==0x4800&&!ext);
  assert(console_event(&ext,1,0xe0)==0xe0&&!ext);
  assert(console_event(&ext,1,0xf0)==0xf0&&!ext);
  assert(bios_event(0x86c6)==0xc6);
  assert(bios_event(0x12e0)==0xe0);
  assert(bios_event(0x48e0)==0x4800);
  assert(bios_event(0x3b00)==0x3b00);
  assert(bios_event(0xe00d)==13);
  /* Actual console bytes used by the editor must map to UTF-8. */
  {
   static const u8 ptkeys[]={0xc6,0xe4,0x87,0x82,0xe0};
   static const u8 expected[]={0xc3,0xa3,0xc3,0xb5,0xc3,0xa7,0xc3,0xa9,0xc3,0x93};
   for(i=0;i<sizeof ptkeys;i++)native[i]=(char)console_event(&ext,1,ptkeys[i]);
   native[sizeof ptkeys]=0;
   assert(encode(encoded,sizeof encoded,native)==sizeof expected);
   assert(!memcmp(encoded,expected,sizeof expected));
  }
 }
 /* Complete high-byte round trip and representative Portuguese characters. */
 for(i=128;i<256;i++){single[0]=i;n=encode(encoded,sizeof encoded,single);assert(n>=2&&n<=3);assert(decode(native,160,encoded,n)==1&&(u8)native[0]==i);}
 n=decode(native,160,(const u8*)pt,strlen(pt));assert(strcmp(native,dospt)==0);assert(encode(encoded,sizeof encoded,native)==strlen(pt));assert(!memcmp(encoded,pt,strlen(pt)));
 assert(decode(native,160,(const u8*)"a\xf0\x9f\x98\x80" "b\x1b\xc0\xaf",9)==6);assert(!strcmp(native,"a?b???"));
 assert(decode(native,160,(const u8*)"\xe2\x82",2)==1&&native[0]=='?');
 memset(native,0xc6,67);native[67]=0;assert(encode(encoded,133,native)==134);
 /* Preserve the original APP_START / DEVICE_QUERY framing. */
 /* Initial UART boot chatter is ignored; three attempts maximum. */
 wire_n=0;fake_ticks=100;start();
 assert(pending==BOOT_WAIT&&deadline==155&&!wire_n&&!online&&loading);
 incoming(info,64);assert(!wire_n&&pending==BOOT_WAIT&&!online);
 rx_overflow(0x18);assert(pending==BOOT_WAIT&&!wire_n);
 for(i=1;i<=3;i++){
  fake_ticks=deadline;wire_n=0;timeout();expect_cmd(1,20);
  assert(pending==STARTING&&boot_attempts==i);
  fake_ticks=deadline;wire_n=0;timeout();assert(!wire_n);
  if(i<3)assert(pending==BOOT_WAIT&&loading);else assert(!online&&!pending&&!loading);
 }
 /* Manual F5 can start a fresh handshake; a lost startup read is retried. */
 start();assert(pending==BOOT_WAIT&&boot_attempts==0);
 fake_ticks=deadline;timeout();expect_cmd(1,20);
 memcpy(info+58,"HELTEC",6);wire_n=0;incoming(info,64);expect_cmd(22,2);
 rx_overflow(0x02);assert(!online&&pending==BOOT_WAIT&&boot_attempts==1&&loading&&!contacts_ok);
 fake_ticks=deadline;wire_n=0;timeout();expect_cmd(1,20);assert(pending==STARTING&&boot_attempts==2);
 memcpy(info+58,"HELTEC",6);wire_n=0;incoming(info,64);expect_cmd(22,2);assert(online&&strcmp(node,"HELTEC")==0&&pending==DEVICE);
 incoming(dev,sizeof dev);assert(max_channels==3&&stage==1);
 step(31,2);assert(wire[4]==0&&pending==CHANNEL);
 channel_reply(2,"wrong index");assert(pending==CHANNEL&&!known[2]);
 channel_reply(0,"Public");step(31,2);assert(wire[4]==1);
 channel_reply(1,"");assert(known[1]&&!ready_channel(1));
 step(31,2);assert(wire[4]==2);channel_reply(2,"#Portugal");
 step(4,1);incoming(cs,sizeof cs);memcpy(contact+1,dm+1,6);contact[33]=1;memcpy(contact+100,"Jos\xc3\xa9",5);incoming(contact,sizeof contact);
 contact[1]=9;memcpy(contact+100,"Outro",6);incoming(contact,sizeof contact);
 incoming(ce,sizeof ce);assert(contacts_ok&&nc==2);assert(strcmp(contacts[0].name,"Jos\x82")==0);
 step(20,1);incoming(bat,sizeof bat);assert(battery==3700);wire_n=0;service();assert(!loading);step(10,1);
 /* Receive both channel formats and private messages with actual names. */
 memcpy(msg+8,pt,strlen(pt));incoming(msg,8+strlen(pt));assert(!pending&&want_poll);assert(!strncmp(hist(0),"[Public] Ol\xa0",12));
 step(10,1);memcpy(v3+11,"Teste: Ol\xc3\xa1",11);incoming(v3,22);assert(!strcmp(hist(count-1),"[#Portugal] Teste: Ol\xa0"));
 step(10,1);incoming(dm,sizeof dm);assert(!strcmp(hist(count-1),"DM Jos\x82: O\xa0"));
 step(10,1);incoming(done,1);
 /* Channel send: CP850 editor converted to UTF-8 payload, with correct channel. */
 channel=2;copy(input,dospt,MAX_TEXT);editlen=slen(input);send_text();assert(send_queued);
 step(5,1);wire_n=0;incoming(clock,5);expect_cmd(3,7+strlen(pt));assert(wire[5]==2&&wire[6]==0x78&&wire[9]==0x12&&!memcmp(wire+10,pt,strlen(pt)));incoming(ok,1);assert(!editlen&&!pending);
 /* Private message: correct prefix, not marked delivered until the matching ACK. */
 dm_mode=1;contact_sel=0;copy(input,"Ol\xa0",MAX_TEXT);editlen=3;send_text();step(5,1);wire_n=0;incoming(clock,5);expect_cmd(2,17);assert(!memcmp(wire+10,dm+1,6)&&!memcmp(wire+16,"Ol\xc3\xa1",4));
 incoming(sent,sizeof sent);assert(ack_wait&&!editlen);incoming(badack,sizeof badack);assert(ack_wait);incoming(ack,sizeof ack);assert(!ack_wait);
 /* Error preserves draft; unknown/empty destinations and ambiguous prefixes refused. */
 dm_mode=0;channel=2;copy(input,"RETRY",MAX_TEXT);editlen=5;send_text();step(5,1);incoming(err,1);assert(!pending&&editlen==5);
 channel=1;send_text();assert(!send_queued);dm_mode=1;contact_sel=0;memcpy(contacts[1].key,contacts[0].key,6);assert(!destination_ok());contacts[1].key[0]=9;
 /* Local filters (fold accents without stripping them); discard only future RX. */
 rules[0].kind=1;rules[0].enabled=1;copy(rules[0].value,"aviso",80);rule_count=1;n=count;
 show_rx_channel((const u8*)"AVISO: test",11,0);assert(count==n&&blocked==1);
 show_rx_channel((const u8*)"Avisos: test",12,0);assert(count==n+1);
 rules[1].kind=2;rules[1].enabled=1;copy(rules[1].value,"\xc7",80);rule_count=2; /* uppercase A-tilde = C7 */
 show_rx_channel((const u8*)"Nome: amanh\xc3\xa3",14,0);assert(blocked==2);
 receive(0x3e);receive(0xff);receive(0xff);assert(!phase);
 rule_count=0;for(i=0;i<100;i++)incoming(msg,8+strlen(pt));assert(count==HIST);
 assert(elapsed(5,0x1800b0));timeout();assert(!online&&!pending&&editlen==5);
 wire_n=0;demo_start();dm_mode=0;channel=0;send_text();assert(!wire_n&&!editlen);
 /* Isolated views, unread counts, safe reply selection, and draft handling. */
 {
  static const u8 jose[]="Jos\xc3\xa9: Ola";
  static const u8 maria[]="Maria: Outro canal";
  static const u8 newmsg[]="Novo: Mensagem recente";
  static const u8 other_key[]={9,8,7,6,5,4};
  unsigned original_slot, retro_slot, private_slot, unknown_slot;
  count=first=scroll=editlen=0;input[0]=0;mode=CHAT;reply_slot=HIST;
  pending=loading=send_queued=ack_wait=0;demo=online=1;dm_mode=channel=0;
  memset(unread,0,sizeof unread);
  channel_set(0,"Public");channel_set(1,"#Retro");channel_set(2,"#Portugal");
  channel_token[0]=123;channel_token[1]=456;
  wire_n=0;
  show_rx_channel(jose,sizeof jose-1,0);original_slot=first;
  show_rx_channel(maria,sizeof maria-1,1);retro_slot=(first+1)%HIST;
  show_rx_dm((const u8*)"Privada",7,contacts[0].key);private_slot=(first+2)%HIST;
  show_rx_dm((const u8*)"Desconhecido",11,other_key);unknown_slot=(first+3)%HIST;
  assert(count==4&&visible_count()==1&&unread[1]==1);
  assert(visible(original_slot)&&!visible(retro_slot)&&!visible(private_slot)&&!visible(unknown_slot));
  reply_begin();assert(mode==REPLY&&reply_slot==original_slot);
  show_rx_channel(newmsg,sizeof newmsg-1,0);
  assert(reply_slot==original_slot&&reply_tags[original_slot]==1);
  assert(reply_apply()&&mode==CHAT&&!wire_n&&!send_queued);
  assert(!strcmp(input,"@[Jos\x82] ")&&channel==0);
  assert(encode(encoded,sizeof encoded,input)==9&&!memcmp(encoded,"@[Jos\xc3\xa9] ",9));
  reply_begin();assert(reply_slot!=original_slot);
  reply_move(-1);assert(reply_slot==original_slot);
  assert(reply_apply()&&!strcmp(input,"@[Jos\x82] "));
  add(input,"Tudo bem?",MAX_TEXT);editlen=slen(input);
  send_text();assert(!wire_n&&!editlen&&visible_count()==3);
  reply_begin();assert(reply_slot!=((first+count-1)%HIST));reply_cancel();
  channel=1;scroll=0;assert(visible_count()==1&&visible(retro_slot));
  reply_begin();assert(reply_slot==retro_slot);
  assert(reply_apply()&&!strcmp(input,"@[Maria] ")&&channel==1);
  editlen=0;input[0]=0;dm_mode=1;contact_sel=0;
  assert(visible_count()==1&&visible(private_slot)&&!visible(unknown_slot));
  reply_begin();assert(reply_slot==private_slot&&reply_tags[private_slot]==257);
  assert(reply_apply()&&dm_mode&&contact_sel==0&&!editlen&&!wire_n);
  dm_mode=0;channel=0;
  mode=ACTIVITY;assert(visible_count()==count);mode=CHAT;
  channel_token[0]++;assert(!visible(original_slot));channel_token[0]--;
  assert(visible(original_slot));
  memset(input,'x',MAX_TEXT-1);input[MAX_TEXT-1]=0;editlen=MAX_TEXT-1;
  reply_begin();assert(!reply_apply()&&editlen==MAX_TEXT-1&&input[0]=='x'&&!wire_n);reply_cancel();
  input[0]=0;editlen=0;
  show_rx_channel((const u8*)"[Bad]: Text",11,0);assert(!reply_tags[(first+count-1)%HIST]);
  show_rx_channel((const u8*)"\xf0\x9f\x98\x80: Text",10,0);assert(!reply_tags[(first+count-1)%HIST]);
  show_rx_channel((const u8*)"Unknown: Text",13,9);assert(!visible((first+count-1)%HIST));
  reply_begin();assert(reply_slot<HIST);
  for(i=0;i<HIST;i++)show_rx_channel(newmsg,sizeof newmsg-1,0);
  assert(reply_slot==HIST&&!reply_apply()&&!editlen&&!wire_n);
  reply_cancel();reply_begin();assert(reply_slot<HIST);
  boot_reset();assert(reply_slot==HIST&&!reply_apply());
  channel_set(0,"Public");assert(visible_count()>0);
  for(i=0;i<HIST;i++)assert(!reply_tags[i]);
 }
 {
  char path[13],dmfile[13],data[100]={0};u8 reply[50];int h;
  char tmp[]="/tmp/mesh4XXXXXX";
  assert(mkdtemp(tmp)&&chdir(tmp)==0);
  rule_count=1;rules[0].kind=1;rules[0].enabled=1;copy(rules[0].value,"aviso",80);
  theme=2;com=3;baud=19200;english=bell=logging=1;settings(1);
  theme=rule_count=english=bell=logging=0;com=1;baud=115200;settings(0);
  assert(!diskerr&&theme==2&&com==3&&baud==19200&&english&&bell&&logging&&rule_count==1&&!strcmp(rules[0].value,"aviso"));
  identified=1;demo=0;online=1;loading=pending=0;max_channels=3;channel_set(1,"");
  filename(path,1,0);filename(dmfile,256,contacts[0].key);assert(strcmp(path,dmfile));
  archive("ola",1,0);archive("adeus",1,0);
  h=open(path,O_RDONLY);assert(h>=0&&read(h,data,100)==12&&!strcmp(data,"ola\r\nadeus\r\n"));close(h);
  archive("dm",256,contacts[0].key);assert(!access(dmfile,F_OK));
  logging=0;archive("disabled",1,0);h=open(path,O_RDONLY);assert(read(h,data,100)==12);close(h);
  wipe();copy(cname,"Retro",32);copy(secret,"00112233445566778899AABBCCDDEEFF",32);
  cfgslot=0;assert(!makecfg());cfgslot=1;assert(makecfg()&&cfg[35]==17&&cfg[49]==255);
  wire_n=0;configure();expect_cmd(32,50);assert(!known[1]&&pending==WRITE_CH);
  memcpy(reply,cfg,50);reply[0]=18;wire_n=0;incoming(ok,1);expect_cmd(31,2);assert(pending==CHECK_CH);
  incoming(reply,50);assert(!pending&&ready_channel(1)&&!strcmp(channels[1],"Retro")&&!secret[0]);
  copy(cname,"New",32);copy(secret,"00112233445566778899AABBCCDDEEFF",32);
  configure();incoming(ok,1);incoming(reply,50);assert(!known[1]&&!secret[0]&&!pending);
  channel=0;dm_mode=0;channel_set(0,"Public");mode=CHAT;rule_count=0;
  count=first=0;togglelog();assert(logging&&!logerr);
  show_rx_channel((const u8*)"Ana: ola",8,0);
  copy(input,"teste",MAX_TEXT);editlen=5;accepted(ok,1);
  readlog();assert(mode==ARCHIVE&&savedn==4&&strstr(saved[2],"Ana: ola")&&strstr(saved[3],"teste"));
  {
   u8 rows[128];unsigned w=written;mode=CHAT;
   assert(chatrows(rows)==4&&prior==2&&!strcmp(rowtext(rows[0]),"ola"));
   assert(chatrows(rows)==4&&visible_count()==4);
   channel=1;assert(chatrows(rows)==0);
   channel=0;assert(chatrows(rows)==4&&written==w);
   count=first=0;cached[0]=0;logging=0;
   assert(chatrows(rows)==4&&prior==4&&strstr(rowtext(rows[3]),"teste"));
   contacts_ok=1;nc=1;contact_sel=0;dm_mode=1;contacts[0].type=1;
   assert(chatrows(rows)==1&&!strcmp(rowtext(rows[0]),"dm"));
   dm_mode=0;logging=1;assert(chatrows(rows)==4);
   show_rx_channel((const u8*)"Ana: ola",8,0);
   assert(chatrows(rows)==5&&written==w+1);
   readlog();mode=CHAT;assert(chatrows(rows)==5&&prior==4);
   puts("OK: restart, channel and DM restore, no rewrites, repeated message retained");
  }
  for(i=0;i<120;i++)archive("0123456789012345678901234567890123456789012345678901234567890123456789",1,0);
  archive("fim",1,0);readlog();assert(savedn>=64&&!strcmp(saved[(savedn-1)%65],"fim"));
  togglelog();assert(!logging);
  puts("OK: live channel RX/TX, archive reopen, small and large files");
  unlink(path);unlink(dmfile);unlink("MESHTERM.CFG");assert(chdir("/")==0);rmdir(tmp);
  puts("OK: config, filters, logging, protected Public, channel write/readback and mismatch");
 }
 puts("OK: separated conversations, unread counts, CP850 mentions, reply selection, draft bounds, DM, archive, overwrite safety");
 puts("OK: boot wait, bounded retry, UART error recovery, DOS keyboard stream, BIOS fallback, 128 CP850 round trips, Portuguese UTF-8, strict decoding, channel names, contacts, RX, TX, ACK, filters, bounds, DEMO");
 return 0;
}
