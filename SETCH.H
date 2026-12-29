static u8 cfg[50],cfgslot;
static char cname[33],secret[33];
static void wipe(void){unsigned i;for(i=0;i<33;i++)secret[i]=cname[i]=0;for(i=0;i<50;i++)cfg[i]=0;}
static int makecfg(void){
 unsigned i,n;cfg[0]=32;cfg[1]=cfgslot;
 for(i=2;i<50;i++)cfg[i]=0;
 n=encode(cfg+2,31,cname);
 if(!n||n>31||slen(secret)!=32||!cfgslot||cfgslot>=max_channels||!known[cfgslot])return 0;
 for(i=0;i<32;i++){u8 c=secret[i];if(c>='a'&&c<='f')c-=32;
 if(c>='0'&&c<='9')c-='0';else if(c>='A'&&c<='F')c-='A'-10;else return 0;
 cfg[34+i/2]=(cfg[34+i/2]<<4)|c;}
 for(i=34;i<50;i++)if(cfg[i])return 1;
 return 0;
}
static void configure(void){
 if(!online||loading||pending||locked()||demo||!makecfg()){say(T("Ocupado ou dados invalidos.","Busy or invalid data."));return;}
 if(request(cfg,50,WRITE_CH)){known[cfgslot]=0;deadline=ticks()+110;mode=CHAT;say(T("A gravar canal...","Writing channel..."));}
 else {wipe();mode=CHAT;}
}
