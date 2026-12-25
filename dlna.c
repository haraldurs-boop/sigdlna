/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ------------------------------------------------------------------------
 * sigdlna — lágmarks DLNA/UPnP MediaServer fyrir Abigs (Sigma EM8623)
 * Linux 2.4.22, ARMv4T no-MMU, uClibc/bFLT. FREESTANDING: engin libc,
 * hráir OABI-syscalls (swi 0x9000<nr>). Byggt á ráðgjöf Carbon (A2).
 *
 * Eitt ferli, select() + non-blocking. Engin fork/malloc. Allir bufferar static.
 * Þjónar ContentDirectory + ConnectionManager, streymir skrám með Range.
 *
 * Stilling: MEDIADIR (mappan sem er skönnuð), HTTP_PORT.
 * Smíði: sjá build.sh.  (libgcc linkað fyrir 64-bita deilingu).
 * --------------------------------------------------------------------- */

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned long long u64;

/* ---- stillingar ---- */
#ifndef MEDIADIR
#define MEDIADIR "/mnt/hd0"
#endif
#ifndef HTTP_PORT
#define HTTP_PORT 8200
#endif
#define IFNAME   "eth0"

#define NSLOT    8
#define INBUF    8192
#define OUTBUF   131072          /* per client: control svör OG skráabútar */
#define MAXNODE  8192
#define NAMEMAX  256

/* ---- fastar ---- */
#define AF_INET 2
#define SOCK_STREAM 1
#define SOCK_DGRAM  2
#define SOL_SOCKET 1
#define SO_REUSEADDR 2
#define IPPROTO_IP 0
#define IP_MULTICAST_IF   32
#define IP_MULTICAST_TTL  33
#define IP_ADD_MEMBERSHIP 35
#define MSG_NOSIGNAL 0x4000
#define O_RDONLY 0
#define O_LARGEFILE 0x20000      /* ARM! (ekki 0x8000) */
#define O_DIRECTORY 0x4000       /* ARM */
#define O_NONBLOCK 0x800
#define F_GETFL 3
#define F_SETFL 4
#define SEEK_SET 0
#define SEEK_END 2
#define SIOCGIFADDR   0x8915
#define SIOCGIFHWADDR 0x8927
#define EAGAIN 11

/* =======================================================================
 * Hráir OABI-syscalls (swi 0x900000 | nr)
 * ===================================================================== */
static long sys_exit(long a){register long r0 asm("r0")=a;
  asm volatile("swi 0x900001"::"r"(r0):"memory"); for(;;); return 0;}
static long sys_read(long fd,void*b,long n){register long r0 asm("r0")=fd;
  register long r1 asm("r1")=(long)b; register long r2 asm("r2")=n;
  asm volatile("swi 0x900003":"+r"(r0):"r"(r1),"r"(r2):"memory"); return r0;}
static long sys_write(long fd,const void*b,long n){register long r0 asm("r0")=fd;
  register long r1 asm("r1")=(long)b; register long r2 asm("r2")=n;
  asm volatile("swi 0x900004":"+r"(r0):"r"(r1),"r"(r2):"memory"); return r0;}
static long sys_open(const char*p,long fl,long mo){register long r0 asm("r0")=(long)p;
  register long r1 asm("r1")=fl; register long r2 asm("r2")=mo;
  asm volatile("swi 0x900005":"+r"(r0):"r"(r1),"r"(r2):"memory"); return r0;}
static long sys_close(long fd){register long r0 asm("r0")=fd;
  asm volatile("swi 0x900006":"+r"(r0)::"memory"); return r0;}
static long sys_ioctl(long fd,long req,void*arg){register long r0 asm("r0")=fd;
  register long r1 asm("r1")=req; register long r2 asm("r2")=(long)arg;
  asm volatile("swi 0x900036":"+r"(r0):"r"(r1),"r"(r2):"memory"); return r0;}
static long sys_fcntl(long fd,long cmd,long arg){register long r0 asm("r0")=fd;
  register long r1 asm("r1")=cmd; register long r2 asm("r2")=arg;
  asm volatile("swi 0x900037":"+r"(r0):"r"(r1),"r"(r2):"memory"); return r0;}
static long sys_newselect(long n,void*r,void*w,void*e,void*t){
  register long r0 asm("r0")=n; register long r1 asm("r1")=(long)r;
  register long r2 asm("r2")=(long)w; register long r3 asm("r3")=(long)e;
  register long r4 asm("r4")=(long)t;
  asm volatile("swi 0x90008e":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"r"(r4):"memory"); return r0;}
static long sys_socketcall(long call,long*args){register long r0 asm("r0")=call;
  register long r1 asm("r1")=(long)args;
  asm volatile("swi 0x900066":"+r"(r0):"r"(r1):"memory"); return r0;}
static long sys_llseek(u32 fd,u32 hi,u32 lo,u64*res,u32 wh){register long r0 asm("r0")=fd;
  register long r1 asm("r1")=hi; register long r2 asm("r2")=lo;
  register long r3 asm("r3")=(long)res; register long r4 asm("r4")=wh;
  asm volatile("swi 0x90008c":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"r"(r4):"memory"); return r0;}
static long sys_getdents64(long fd,void*b,long n){register long r0 asm("r0")=fd;
  register long r1 asm("r1")=(long)b; register long r2 asm("r2")=n;
  asm volatile("swi 0x9000d9":"+r"(r0):"r"(r1),"r"(r2):"memory"); return r0;}

/* socketcall wrappers */
static long s_socket(long dom,long ty,long pr){long a[3]={dom,ty,pr};return sys_socketcall(1,a);}
static long s_bind(long fd,void*sa,long l){long a[3]={fd,(long)sa,l};return sys_socketcall(2,a);}
static long s_listen(long fd,long bk){long a[2]={fd,bk};return sys_socketcall(4,a);}
static long s_accept(long fd){long a[3]={fd,0,0};return sys_socketcall(5,a);}
static long s_send(long fd,const void*b,long n,long fl){long a[4]={fd,(long)b,n,fl};return sys_socketcall(9,a);}
static long s_sendto(long fd,const void*b,long n,long fl,void*to,long tl){
  long a[6]={fd,(long)b,n,fl,(long)to,tl};return sys_socketcall(11,a);}
static long s_recvfrom(long fd,void*b,long n,long fl,void*fr,void*fl2){
  long a[6]={fd,(long)b,n,fl,(long)fr,(long)fl2};return sys_socketcall(12,a);}
static long s_setsockopt(long fd,long lv,long on,void*ov,long ol){
  long a[5]={fd,lv,on,(long)ov,ol};return sys_socketcall(14,a);}

/* =======================================================================
 * Litlar streng-/talna-aðgerðir (ekkert libc)
 * ===================================================================== */
static void mcpy(void*d,const void*s,long n){u8*a=d;const u8*b=s;while(n--)*a++=*b++;}
static void mset(void*d,int c,long n){u8*a=d;while(n--)*a++=(u8)c;}
/* öryggisnet ef gcc gefur út memcpy/memset köll (ekkert libc til staðar) */
void* memcpy(void*d,const void*s,unsigned long n){mcpy(d,s,(long)n);return d;}
void* memset(void*d,int c,unsigned long n){mset(d,c,(long)n);return d;}
static long slen(const char*s){long n=0;while(s[n])n++;return n;}
static int  lc(int c){return (c>='A'&&c<='Z')?c+32:c;}
static int  scmp(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return (u8)*a-(u8)*b;}
static int  sncmp_ci(const char*a,const char*b,long n){/* a vs b, n stafir, ci */
  for(long i=0;i<n;i++){int x=lc((u8)a[i]),y=lc((u8)b[i]);if(x!=y)return x-y;if(!x)return 0;}return 0;}
/* leita að undirstreng (case-insensitive), skilar bendi eða 0 */
static const char* sstr_ci(const char*h,const char*n){
  long nl=slen(n); if(!nl) return h;
  for(;*h;h++){ if(sncmp_ci(h,n,nl)==0) return h; } return 0;}
static const char* sstr_cin(const char*h,long hl,const char*n){
  long nl=slen(n); for(long i=0;i+nl<=hl;i++){ if(sncmp_ci(h+i,n,nl)==0) return h+i; } return 0;}
/* parse u64 úr streng (stöðvar á fyrsta ótölustaf) */
static u64 p_u64(const char*s){u64 v=0;while(*s>='0'&&*s<='9'){v=(v<<3)+(v<<1)+(*s-'0');s++;}return v;}
static int p_int(const char*s){int v=0;int neg=0;if(*s=='-'){neg=1;s++;}
  while(*s>='0'&&*s<='9'){v=v*10+(*s-'0');s++;}return neg?-v:v;}

/* appenderar: skila nýjum enda */
static char* ap(char*d,const char*s){while(*s)*d++=*s++;return d;}
static char* apn(char*d,const char*s,long n){while(n--)*d++=*s++;return d;}
/* u64 -> aukastafir án deilingar/margföldunar (double-dabble, bara shift/add) */
static char* ap_u64(char*d,u64 v){
  if(!v){*d++='0';return d;}
  u8 bcd[20]; mset(bcd,0,20);
  for(int i=0;i<64;i++){
    for(int j=0;j<20;j++) if(bcd[j]>=5) bcd[j]+=3;
    int carry=(int)((v>>63)&1); v<<=1;
    for(int j=0;j<20;j++){ int nc=(bcd[j]>>3)&1; bcd[j]=(u8)(((bcd[j]<<1)|carry)&0xf); carry=nc; }
  }
  int j=19; while(j>0 && bcd[j]==0) j--;
  for(;j>=0;j--)*d++=(char)('0'+bcd[j]);
  return d;
}
static char* ap_int(char*d,int v){if(v<0){*d++='-';v=-v;}return ap_u64(d,(u64)(unsigned)v);}
/* XML-escape inn í d */
static char* ap_xml(char*d,const char*s){
  for(;*s;s++){switch(*s){
    case '&':d=ap(d,"&amp;");break; case '<':d=ap(d,"&lt;");break;
    case '>':d=ap(d,"&gt;");break; case '"':d=ap(d,"&quot;");break;
    default:*d++=*s;}} return d;}

/* =======================================================================
 * fd_set hjálp (1024 bit = 32 * u32)
 * ===================================================================== */
typedef struct { u32 b[32]; } fdset;
static void FZ(fdset*s){mset(s,0,sizeof(*s));}
static void FS(fdset*s,int fd){s->b[fd>>5]|=(1u<<(fd&31));}
static int  FI(fdset*s,int fd){return (s->b[fd>>5]>>(fd&31))&1;}

/* =======================================================================
 * Net-hjálp
 * ===================================================================== */
static u16 htons16(u16 p){return (u16)(((p&0xff)<<8)|((p>>8)&0xff));}
/* sockaddr_in = 16 bæti */
struct sain { u16 fam; u16 port; u32 addr; u8 pad[8]; };

static u32 g_ip;           /* eth0 IP (network byte order) */
static u8  g_mac[6];
static char g_ipstr[16];   /* "a.b.c.d" */

static char* ap_ip(char*d,u32 ip){ /* network-order u32 -> dotted */
  d=ap_u64(d, ip      &0xff);*d++='.'; d=ap_u64(d,(ip>>8) &0xff);*d++='.';
  d=ap_u64(d,(ip>>16)&0xff);*d++='.'; d=ap_u64(d,(ip>>24)&0xff); return d;}

static void get_ifinfo(long s){
  u8 ifr[40]; mset(ifr,0,sizeof(ifr));
  mcpy(ifr,IFNAME,slen(IFNAME));
  if(sys_ioctl(s,SIOCGIFADDR,ifr)==0) mcpy(&g_ip,ifr+20,4);   /* sockaddr.addr @ +20 */
  mset(ifr,0,sizeof(ifr)); mcpy(ifr,IFNAME,slen(IFNAME));
  if(sys_ioctl(s,SIOCGIFHWADDR,ifr)==0) mcpy(g_mac,ifr+18,6); /* sa_data @ +18 */
  char*p=ap_ip(g_ipstr,g_ip); *p=0;
}

/* =======================================================================
 * Miðlatré (stigveldi: möppur = container, skrár = item). ObjectID = nóðuvísir.
 * Nóða 0 = rót (= MEDIADIR). BFS-skönnun, latar stærðir.
 * ===================================================================== */
struct node { int parent; u8 is_dir; u8 is_audio; u8 has_media; u8 poster; /*0=?,1=já,2=nei*/
              char name[NAMEMAX]; u64 size; const char* mime; };
static struct node N[MAXNODE];
static int g_nnode;

/* mime eftir endingu; setur *audio=1 fyrir hljóð. 0 ef ekki miðlaskrá. */
static const char* ext_info(const char*name,int*audio){
  *audio=0; long n=slen(name); const char*e=name+n;
  while(e>name&&*e!='.')e--; if(*e!='.')return 0;
  if(!sncmp_ci(e,".mkv",5)) return "video/x-matroska";
  if(!sncmp_ci(e,".mp4",5)||!sncmp_ci(e,".m4v",5)) return "video/mp4";
  if(!sncmp_ci(e,".avi",5)) return "video/x-msvideo";
  if(!sncmp_ci(e,".ts",4)||!sncmp_ci(e,".m2ts",6)) return "video/vnd.dlna.mpeg-tts";
  if(!sncmp_ci(e,".mpg",5)||!sncmp_ci(e,".mpeg",6)) return "video/mpeg";
  if(!sncmp_ci(e,".mov",5)) return "video/quicktime";
  if(!sncmp_ci(e,".wmv",5)) return "video/x-ms-wmv";
  if(!sncmp_ci(e,".mp3",5)){*audio=1;return "audio/mpeg";}
  if(!sncmp_ci(e,".flac",6)){*audio=1;return "audio/x-flac";}
  if(!sncmp_ci(e,".m4a",5)){*audio=1;return "audio/mp4";}
  if(!sncmp_ci(e,".wav",5)){*audio=1;return "audio/x-wav";}
  if(!sncmp_ci(e,".ogg",5)){*audio=1;return "audio/ogg";}
  if(!sncmp_ci(e,".wma",5)){*audio=1;return "audio/x-ms-wma";}
  return 0;
}
static u64 file_size(const char*path){
  long fd=sys_open(path,O_RDONLY|O_LARGEFILE,0); if(fd<0)return 0;
  u64 sz=0; sys_llseek((u32)fd,0,0,&sz,SEEK_END); sys_close(fd); return sz;
}
/* full slóð nóðu (gengur upp foreldrakeðju). Rót (0) = MEDIADIR. */
static void node_path(int id,char*out){
  int st[40]; int n=0; int x=id;
  while(x>0 && n<40){ st[n++]=x; x=N[x].parent; }
  char*p=ap(out,MEDIADIR);
  for(int i=n-1;i>=0;i--){ if(p[-1]!='/')*p++='/'; p=ap(p,N[st[i]].name); }
  *p=0;
}
static int skip_name(const char*nm){
  if(nm[0]=='.'||nm[0]=='$') return 1;
  if(!scmp(nm,"System Volume Information")||!scmp(nm,"RECYCLER")) return 1;
  return 0;
}
/* getdents64 entry: u64 ino; s64 off; u16 reclen; u8 type; char name[] (name @ +19) */
static void scan_media(void){
  N[0].parent=-1; N[0].is_dir=1; N[0].name[0]=0; N[0].size=0; g_nnode=1;
  static u8 buf[16384]; static char path[1024];
  for(int cur=0; cur<g_nnode; cur++){
    if(!N[cur].is_dir) continue;
    node_path(cur,path);
    long fd=sys_open(path,O_RDONLY|O_DIRECTORY,0); if(fd<0) continue;
    for(;;){
      long nb=sys_getdents64(fd,buf,sizeof(buf)); if(nb<=0)break;
      long off=0;
      while(off<nb){
        u16 reclen; mcpy(&reclen,buf+off+16,2);
        const char*nm=(const char*)(buf+off+19);
        long adv=reclen; off+=adv;
        if(skip_name(nm)) continue;
        if(g_nnode>=MAXNODE) continue;
        int audio=0; const char*mime=ext_info(nm,&audio);
        if(mime){                                  /* miðlaskrá */
          int k=g_nnode++; N[k].parent=cur; N[k].is_dir=0; N[k].is_audio=(u8)audio;
          long ln=slen(nm); if(ln>=NAMEMAX)ln=NAMEMAX-1; mcpy(N[k].name,nm,ln); N[k].name[ln]=0;
          N[k].mime=mime; N[k].size=0;             /* lat: reiknað við vafur */
        } else {                                   /* kannski mappa — staðfesta með open */
          static char tp[1024]; char*e=ap(tp,path); if(e[-1]!='/')*e++='/'; e=ap(e,nm); *e=0;
          long tfd=sys_open(tp,O_RDONLY|O_DIRECTORY,0);
          if(tfd>=0){ sys_close(tfd);
            int k=g_nnode++; N[k].parent=cur; N[k].is_dir=1; N[k].is_audio=0;
            long ln=slen(nm); if(ln>=NAMEMAX)ln=NAMEMAX-1; mcpy(N[k].name,nm,ln); N[k].name[ln]=0;
            N[k].size=0;
          } /* annars: ekki mappa og ekki miðill -> sleppt */
        }
      }
    }
    sys_close(fd);
  }
}
static int node_children(int id){ int c=0; for(int i=0;i<g_nnode;i++) if(N[i].parent==id)c++; return c; }

/* --- has_media: merkja möppur sem eiga spilanlegan afkomanda (botn-upp) --- */
static void compute_has_media(void){
  for(int i=g_nnode-1;i>=1;i--){
    if(!N[i].is_dir) { if(N[i].parent>=0) N[N[i].parent].has_media=1; }
    else if(N[i].has_media && N[i].parent>=0) N[N[i].parent].has_media=1;
  }
}
static int is_digit(int c){ return c>='0'&&c<='9'; }
/* natural compare (case-insensitive), S01E2 < S01E10 */
static int nat_cmp(const char*a,const char*b){
  while(*a&&*b){
    if(is_digit((u8)*a)&&is_digit((u8)*b)){
      const char*ea=a,*eb=b; while(*ea=='0')ea++; while(*eb=='0')eb++;
      const char*na=ea,*nb=eb; while(is_digit((u8)*na))na++; while(is_digit((u8)*nb))nb++;
      long la=na-ea, lb=nb-eb;
      if(la!=lb) return la<lb?-1:1;
      while(ea<na){ if(*ea!=*eb) return (u8)*ea<(u8)*eb?-1:1; ea++;eb++; }
      a=na; b=nb; continue;
    }
    int ca=lc((u8)*a), cb=lc((u8)*b); if(ca!=cb) return ca<cb?-1:1; a++;b++;
  }
  return (u8)*a-(u8)*b;
}
static int is_hidden_dir(const char*nm){
  return !sncmp_ci(nm,"sample",7)||!sncmp_ci(nm,"subs",5)||
         !sncmp_ci(nm,"subtitles",10)||!sncmp_ci(nm,"proof",6)||!sncmp_ci(nm,"screens",8);
}
/* sýnilegt barn? (skrá, eða mappa sem er ekki falin og á miðil) */
static int child_visible(int id){
  if(!N[id].is_dir) return 1;
  if(is_hidden_dir(N[id].name)) return 0;
  return N[id].has_media?1:0;
}
static int node_children_vis(int id){ int c=0; for(int i=0;i<g_nnode;i++) if(N[i].parent==id&&child_visible(i))c++; return c; }

/* --- titlahreinsun --- */
static const char* JUNK[]={ "1080p","720p","2160p","480p","dvdrip","bdrip","brrip","webrip","web-dl",
  "bluray","blu-ray","hdtv","x264","x265","h264","h.264","xvid","divx","ac3","aac","dts","hevc",
  "proper","repack","dvdscr",0 };
/* hreinsa raw -> out (strippa endingu, ._->bil, klippa á rusl-token) */
static void clean_title(const char*raw,char*out){
  char buf[NAMEMAX+8]; long n=slen(raw); if(n>=NAMEMAX)n=NAMEMAX-1; mcpy(buf,raw,n); buf[n]=0;
  /* strippa þekkta miðla-/texta-endingu */
  { char*d=buf+slen(buf); while(d>buf&&*d!='.')d--;
    if(*d=='.'){ int a=0; const char*m=ext_info(buf,&a);
      if(m||!sncmp_ci(d,".nfo",5)||!sncmp_ci(d,".srt",5)) *d=0; } }
  for(char*p=buf;*p;p++){ if(*p=='.'||*p=='_')*p=' '; }
  /* klippa á fyrsta rusl-token */
  long best=-1;
  for(int j=0;JUNK[j];j++){ long L=slen(JUNK[j]);
    for(char*p=buf; p[0]; p++){ if(!sncmp_ci(p,JUNK[j],L)){ long pos=p-buf; if(best<0||pos<best)best=pos; break; } } }
  if(best>=2) buf[best]=0;
  /* trim aftari bil/-/. */
  { long L=slen(buf); while(L>0&&(buf[L-1]==' '||buf[L-1]=='-'||buf[L-1]=='.'))buf[--L]=0; }
  if(slen(buf)<1) mcpy(buf,raw,(slen(raw)>=NAMEMAX?NAMEMAX-1:slen(raw))+1);
  char*o=ap(out,buf); *o=0;
}
/* opna <dir>/<fn>; ef til, skrifa slóð í out og skila 1 */
static int try_file(const char*dir,const char*fn,char*out){
  char*p=ap(out,dir); if(p>out&&p[-1]!='/')*p++='/'; p=ap(p,fn); *p=0;
  long fd=sys_open(out,O_RDONLY,0); if(fd>=0){sys_close(fd);return 1;} return 0;
}
/* finna plakat fyrir skrá-nóðu id -> out, skila 1 */
static int poster_path(int id,char*out){
  int par=N[id].parent; if(par<0)return 0;
  static char dir[1024]; node_path(par,dir);
  static char base[NAMEMAX]; long bl=slen(N[id].name); if(bl>=NAMEMAX)bl=NAMEMAX-1;
  mcpy(base,N[id].name,bl); base[bl]=0;
  { char*d=base+slen(base); while(d>base&&*d!='.')d--; if(*d=='.')*d=0; }
  static char cand[NAMEMAX+16]; char*c;
  c=ap(cand,base); ap(c,"-poster.jpg"); if(try_file(dir,cand,out))return 1;
  c=ap(cand,base); ap(c,"-thumb.jpg");  if(try_file(dir,cand,out))return 1;
  c=ap(cand,base); ap(c,".jpg");        if(try_file(dir,cand,out))return 1;
  { static char dn[NAMEMAX]; long dl=slen(N[par].name); if(dl&&dl<NAMEMAX){ mcpy(dn,N[par].name,dl);dn[dl]=0;
    char*e=ap(dn,".jpg");*e=0; if(try_file(dir,dn,out))return 1; } }
  if(try_file(dir,"poster.jpg",out))return 1;
  if(try_file(dir,"folder.jpg",out))return 1;
  return 0;
}
static int has_poster(int id){
  if(N[id].poster==0){ static char tmp[1200]; N[id].poster = poster_path(id,tmp)?1:2; }
  return N[id].poster==1;
}
/* titill úr .nfo (<title>..</title>) í dir, candidates. skrifar out, skila 1 */
static int nfo_title(int filenode,int titledir,char*out){
  static char dir[1024]; node_path(titledir,dir);
  static char base[NAMEMAX]; long bl=slen(N[filenode].name); if(bl>=NAMEMAX)bl=NAMEMAX-1;
  mcpy(base,N[filenode].name,bl); base[bl]=0;
  { char*d=base+slen(base); while(d>base&&*d!='.')d--; if(*d=='.')*d=0; }
  static char path[1300]; static char nf[NAMEMAX+8]; char*c;
  int ok=0;
  for(int attempt=0; attempt<3 && !ok; attempt++){
    if(attempt==0){ c=ap(nf,base); ap(c,".nfo"); }
    else if(attempt==1){ long dl=slen(N[titledir].name); if(!dl)continue;
      if(dl>=NAMEMAX)dl=NAMEMAX-1; mcpy(nf,N[titledir].name,dl); nf[dl]=0; c=nf+slen(nf); ap(c,".nfo"); }
    else { mcpy(nf,"movie.nfo",10); }
    char*p=ap(path,dir); if(p>path&&p[-1]!='/')*p++='/'; p=ap(p,nf); *p=0;
    long fd=sys_open(path,O_RDONLY,0); if(fd<0)continue;
    static char rd[4096]; long n=sys_read(fd,rd,sizeof(rd)-1); sys_close(fd);
    if(n<=0)continue; rd[n]=0;
    const char*s=sstr_ci(rd,"<title>"); if(!s)continue; s+=7;
    const char*e=sstr_ci(s,"</title>"); if(!e)continue;
    long L=e-s; if(L<=0||L>200)continue;
    char*o=out;                                  /* af-kóða XML-einingar (plain text) */
    for(const char*q=s;q<e;){
      if(*q=='&'){
        if(!sncmp_ci(q,"&amp;",5)){*o++='&';q+=5;continue;}
        if(!sncmp_ci(q,"&lt;",4)){*o++='<';q+=4;continue;}
        if(!sncmp_ci(q,"&gt;",4)){*o++='>';q+=4;continue;}
        if(!sncmp_ci(q,"&quot;",6)){*o++='"';q+=6;continue;}
        if(!sncmp_ci(q,"&apos;",6)){*o++='\'';q+=6;continue;}
        if(!sncmp_ci(q,"&#39;",5)){*o++='\'';q+=5;continue;}
      }
      if(*q=='\r'||*q=='\n'){q++;continue;}
      *o++=*q++;
    }
    *o=0;
    if(slen(out)>=1) ok=1;
  }
  return ok;
}
/* bestur titill fyrir skrá-nóðu filenode; flattened => titledir er mappan */
static void best_title(int filenode,int titledir,int flattened,char*out){
  if(nfo_title(filenode,titledir,out)) return;
  clean_title(flattened? N[titledir].name : N[filenode].name, out);
}
/* ef mappa d er „ein-myndar mappa" (nákvæmlega 1 miðill >50MB, engin miðla-undirmappa)
   skila skrá-nóðu, annars -1 */
static int flatten_target(int d){
  int big=0, vid=-1, mediadir=0;
  for(int i=0;i<g_nnode;i++){
    if(N[i].parent!=d) continue;
    if(N[i].is_dir){ if(child_visible(i)) mediadir=1; }
    else { if(N[i].size==0){ static char fp[1024]; node_path(i,fp); N[i].size=file_size(fp); }
      if(N[i].size > (50ULL<<20)){ big++; vid=i; } }
  }
  if(mediadir) return -1;
  return big==1 ? vid : -1;
}

/* =======================================================================
 * UUID (úr MAC) + DLNA-fánar
 * ===================================================================== */
static char g_uuid[48];
static void make_uuid(void){
  char*p=ap(g_uuid,"uuid:4d696e69-444c-11ef-8000-");
  static const char hx[]="0123456789abcdef";
  for(int i=0;i<6;i++){*p++=hx[g_mac[i]>>4];*p++=hx[g_mac[i]&15];}
  *p=0;
}
#define DLNA_FLAGS "DLNA.ORG_OP=01;DLNA.ORG_CI=0;DLNA.ORG_FLAGS=01700000000000000000000000000000"

/* =======================================================================
 * Client stöðuvél
 * ===================================================================== */
enum { ST_FREE=0, ST_READ, ST_SEND, ST_STREAM };
struct client {
  int fd, used, state, is_head;
  int in_len;
  long out_len, out_sent;
  int  filefd;
  u64  fpos, fend;
  char in[INBUF];
  char out[OUTBUF];
};
static struct client C[NSLOT];

static void cl_close(struct client*c){
  if(c->filefd>=0){sys_close(c->filefd);c->filefd=-1;}
  if(c->fd>=0)sys_close(c->fd);
  c->fd=-1;c->used=0;c->state=ST_FREE;c->in_len=0;c->out_len=c->out_sent=0;
}
static struct client* cl_alloc(int fd){
  for(int i=0;i<NSLOT;i++) if(!C[i].used){
    struct client*c=&C[i]; c->used=1;c->fd=fd;c->state=ST_READ;
    c->is_head=0;c->in_len=0;c->out_len=c->out_sent=0;c->filefd=-1;c->fpos=c->fend=0;
    return c;}
  return 0;
}
static void setnb(long fd){ long fl=sys_fcntl(fd,F_GETFL,0); sys_fcntl(fd,F_SETFL,fl|O_NONBLOCK); }

/* =======================================================================
 * Fast XML (SCPD osfrv.)
 * ===================================================================== */
static const char CDS_SCPD[]=
"<?xml version=\"1.0\"?>\r\n"
"<scpd xmlns=\"urn:schemas-upnp-org:service-1-0\"><specVersion><major>1</major><minor>0</minor></specVersion>"
"<actionList>"
"<action><name>Browse</name><argumentList>"
"<argument><name>ObjectID</name><direction>in</direction><relatedStateVariable>A_ARG_TYPE_ObjectID</relatedStateVariable></argument>"
"<argument><name>BrowseFlag</name><direction>in</direction><relatedStateVariable>A_ARG_TYPE_BrowseFlag</relatedStateVariable></argument>"
"<argument><name>Filter</name><direction>in</direction><relatedStateVariable>A_ARG_TYPE_Filter</relatedStateVariable></argument>"
"<argument><name>StartingIndex</name><direction>in</direction><relatedStateVariable>A_ARG_TYPE_Index</relatedStateVariable></argument>"
"<argument><name>RequestedCount</name><direction>in</direction><relatedStateVariable>A_ARG_TYPE_Count</relatedStateVariable></argument>"
"<argument><name>SortCriteria</name><direction>in</direction><relatedStateVariable>A_ARG_TYPE_SortCriteria</relatedStateVariable></argument>"
"<argument><name>Result</name><direction>out</direction><relatedStateVariable>A_ARG_TYPE_Result</relatedStateVariable></argument>"
"<argument><name>NumberReturned</name><direction>out</direction><relatedStateVariable>A_ARG_TYPE_Count</relatedStateVariable></argument>"
"<argument><name>TotalMatches</name><direction>out</direction><relatedStateVariable>A_ARG_TYPE_Count</relatedStateVariable></argument>"
"<argument><name>UpdateID</name><direction>out</direction><relatedStateVariable>A_ARG_TYPE_UpdateID</relatedStateVariable></argument>"
"</argumentList></action>"
"<action><name>GetSearchCapabilities</name><argumentList><argument><name>SearchCaps</name><direction>out</direction><relatedStateVariable>SearchCapabilities</relatedStateVariable></argument></argumentList></action>"
"<action><name>GetSortCapabilities</name><argumentList><argument><name>SortCaps</name><direction>out</direction><relatedStateVariable>SortCapabilities</relatedStateVariable></argument></argumentList></action>"
"<action><name>GetSystemUpdateID</name><argumentList><argument><name>Id</name><direction>out</direction><relatedStateVariable>SystemUpdateID</relatedStateVariable></argument></argumentList></action>"
"</actionList>"
"<serviceStateTable>"
"<stateVariable sendEvents=\"no\"><name>A_ARG_TYPE_ObjectID</name><dataType>string</dataType></stateVariable>"
"<stateVariable sendEvents=\"no\"><name>A_ARG_TYPE_BrowseFlag</name><dataType>string</dataType></stateVariable>"
"<stateVariable sendEvents=\"no\"><name>A_ARG_TYPE_Filter</name><dataType>string</dataType></stateVariable>"
"<stateVariable sendEvents=\"no\"><name>A_ARG_TYPE_Index</name><dataType>ui4</dataType></stateVariable>"
"<stateVariable sendEvents=\"no\"><name>A_ARG_TYPE_Count</name><dataType>ui4</dataType></stateVariable>"
"<stateVariable sendEvents=\"no\"><name>A_ARG_TYPE_SortCriteria</name><dataType>string</dataType></stateVariable>"
"<stateVariable sendEvents=\"no\"><name>A_ARG_TYPE_Result</name><dataType>string</dataType></stateVariable>"
"<stateVariable sendEvents=\"no\"><name>A_ARG_TYPE_UpdateID</name><dataType>ui4</dataType></stateVariable>"
"<stateVariable sendEvents=\"no\"><name>SearchCapabilities</name><dataType>string</dataType></stateVariable>"
"<stateVariable sendEvents=\"no\"><name>SortCapabilities</name><dataType>string</dataType></stateVariable>"
"<stateVariable sendEvents=\"yes\"><name>SystemUpdateID</name><dataType>ui4</dataType></stateVariable>"
"</serviceStateTable></scpd>";

static const char CMS_SCPD[]=
"<?xml version=\"1.0\"?>\r\n"
"<scpd xmlns=\"urn:schemas-upnp-org:service-1-0\"><specVersion><major>1</major><minor>0</minor></specVersion>"
"<actionList>"
"<action><name>GetProtocolInfo</name><argumentList>"
"<argument><name>Source</name><direction>out</direction><relatedStateVariable>SourceProtocolInfo</relatedStateVariable></argument>"
"<argument><name>Sink</name><direction>out</direction><relatedStateVariable>SinkProtocolInfo</relatedStateVariable></argument>"
"</argumentList></action>"
"<action><name>GetCurrentConnectionIDs</name><argumentList><argument><name>ConnectionIDs</name><direction>out</direction><relatedStateVariable>CurrentConnectionIDs</relatedStateVariable></argument></argumentList></action>"
"</actionList>"
"<serviceStateTable>"
"<stateVariable sendEvents=\"yes\"><name>SourceProtocolInfo</name><dataType>string</dataType></stateVariable>"
"<stateVariable sendEvents=\"yes\"><name>SinkProtocolInfo</name><dataType>string</dataType></stateVariable>"
"<stateVariable sendEvents=\"yes\"><name>CurrentConnectionIDs</name><dataType>string</dataType></stateVariable>"
"</serviceStateTable></scpd>";

/* =======================================================================
 * Svarbygging
 * ===================================================================== */
/* byggir HTTP svar (haus+bufi) fyrir XML/texta inn í c->out, state=ST_SEND */
static void resp_body(struct client*c,const char*ctype,const char*body,long blen){
  char*p=c->out;
  p=ap(p,"HTTP/1.1 200 OK\r\nContent-Type: "); p=ap(p,ctype);
  p=ap(p,"\r\nContent-Length: "); p=ap_u64(p,(u64)blen);
  p=ap(p,"\r\nConnection: close\r\n\r\n");
  mcpy(p,body,blen); p+=blen;
  c->out_len=p-c->out; c->out_sent=0; c->state=ST_SEND;
}
static void resp_simple(struct client*c,const char*status,const char*extra){
  char*p=c->out; p=ap(p,"HTTP/1.1 "); p=ap(p,status);
  p=ap(p,"\r\nContent-Length: 0\r\n"); if(extra)p=ap(p,extra);
  p=ap(p,"Connection: close\r\n\r\n");
  c->out_len=p-c->out; c->out_sent=0; c->state=ST_SEND;
}

/* rootDesc.xml */
static void send_rootdesc(struct client*c){
  static char x[4096]; char*p=x;
  p=ap(p,"<?xml version=\"1.0\"?>\r\n<root xmlns=\"urn:schemas-upnp-org:device-1-0\">"
        "<specVersion><major>1</major><minor>0</minor></specVersion><device>"
        "<deviceType>urn:schemas-upnp-org:device:MediaServer:1</deviceType>"
        "<friendlyName>Abigs Media</friendlyName><manufacturer>Sigma</manufacturer>"
        "<modelName>SigmaDLNA</modelName><modelNumber>1</modelNumber>"
        "<UDN>");
  p=ap(p,g_uuid); p=ap(p,"</UDN>"
        "<dlna:X_DLNADOC xmlns:dlna=\"urn:schemas-dlna-org:device-1-0\">DMS-1.50</dlna:X_DLNADOC>"
        "<serviceList>"
        "<service><serviceType>urn:schemas-upnp-org:service:ContentDirectory:1</serviceType>"
        "<serviceId>urn:upnp-org:serviceId:ContentDirectory</serviceId>"
        "<SCPDURL>/cds.xml</SCPDURL><controlURL>/ctl/ContentDir</controlURL><eventSubURL>/evt/ContentDir</eventSubURL></service>"
        "<service><serviceType>urn:schemas-upnp-org:service:ConnectionManager:1</serviceType>"
        "<serviceId>urn:upnp-org:serviceId:ConnectionManager</serviceId>"
        "<SCPDURL>/cms.xml</SCPDURL><controlURL>/ctl/ConnMgr</controlURL><eventSubURL>/evt/ConnMgr</eventSubURL></service>"
        "</serviceList></device></root>");
  resp_body(c,"text/xml; charset=\"utf-8\"",x,p-x);
}

/* titill: TVÍ-escaped (DIDL er escaped inn í <Result>) */
static char* ap_xx(char*p,const char*s){ for(;*s;s++){ switch(*s){
  case '&':p=ap(p,"&amp;amp;");break; case '<':p=ap(p,"&amp;lt;");break;
  case '>':p=ap(p,"&amp;gt;");break; case '"':p=ap(p,"&amp;quot;");break;
  default:*p++=*s; } } return p; }

/* DIDL <item> fyrir skrá-nóðu fid; titlenode=uppruni titils (flattened: mappan). */
static char* didl_item(char*p,int fid,int titlenode,int flattened){
  struct node*m=&N[fid];
  if(m->size==0){ static char fp[1024]; node_path(fid,fp); m->size=file_size(fp); }
  static char title[256]; best_title(fid,titlenode,flattened,title);
  p=ap(p,"&lt;item id=&quot;"); p=ap_int(p,fid);
  p=ap(p,"&quot; parentID=&quot;"); p=ap_int(p, flattened? N[titlenode].parent : m->parent);
  p=ap(p,"&quot; restricted=&quot;1&quot;&gt;&lt;dc:title&gt;");
  p=ap_xx(p,title);
  p=ap(p,"&lt;/dc:title&gt;&lt;upnp:class&gt;");
  p=ap(p, m->is_audio ? "object.item.audioItem.musicTrack" : "object.item.videoItem");
  p=ap(p,"&lt;/upnp:class&gt;");
  int pst=has_poster(fid);
  if(pst){ p=ap(p,"&lt;upnp:albumArtURI dlna:profileID=&quot;JPEG_TN&quot;&gt;");
    p=ap(p,"http://");p=ap(p,g_ipstr);p=ap(p,":");p=ap_int(p,HTTP_PORT);
    p=ap(p,"/art/");p=ap_int(p,fid);p=ap(p,".jpg&lt;/upnp:albumArtURI&gt;"); }
  /* vídeó-<res> VERÐUR að vera fyrst */
  p=ap(p,"&lt;res size=&quot;"); p=ap_u64(p,m->size);
  p=ap(p,"&quot; protocolInfo=&quot;http-get:*:"); p=ap(p,m->mime);
  p=ap(p,":"DLNA_FLAGS"&quot;&gt;");
  p=ap(p,"http://"); p=ap(p,g_ipstr); p=ap(p,":"); p=ap_int(p,HTTP_PORT);
  p=ap(p,"/media/"); p=ap_int(p,fid); *p++='.';
  { const char*e=m->name+slen(m->name); while(e>m->name&&*e!='.')e--; if(*e=='.')p=ap(p,e+1); }
  p=ap(p,"&lt;/res&gt;");
  if(pst){ p=ap(p,"&lt;res protocolInfo=&quot;http-get:*:image/jpeg:"
      "DLNA.ORG_PN=JPEG_SM;DLNA.ORG_OP=00;DLNA.ORG_CI=0;DLNA.ORG_FLAGS=00D00000000000000000000000000000&quot;&gt;");
    p=ap(p,"http://");p=ap(p,g_ipstr);p=ap(p,":");p=ap_int(p,HTTP_PORT);
    p=ap(p,"/art/");p=ap_int(p,fid);p=ap(p,".jpg&lt;/res&gt;"); }
  p=ap(p,"&lt;/item&gt;");
  return p;
}
/* eitt DIDL <container> fyrir möppu-nóðu id */
static char* didl_container(char*p,int id){
  p=ap(p,"&lt;container id=&quot;"); p=ap_int(p,id);
  p=ap(p,"&quot; parentID=&quot;"); p=ap_int(p, id==0?-1:N[id].parent);
  p=ap(p,"&quot; restricted=&quot;1&quot; childCount=&quot;"); p=ap_int(p,node_children_vis(id));
  p=ap(p,"&quot;&gt;&lt;dc:title&gt;");
  if(id==0) p=ap(p,"Abigs Media"); else { static char t[256]; clean_title(N[id].name,t); p=ap_xx(p,t); }
  p=ap(p,"&lt;/dc:title&gt;&lt;upnp:class&gt;object.container.storageFolder&lt;/upnp:class&gt;&lt;/container&gt;");
  return p;
}

/* SOAP BrowseResponse */
static void send_browse(struct client*c,int objid,int meta,int start,int count){
  static char x[OUTBUF-2048]; char*p=x; int num=0,total=0;
  p=ap(p,"<?xml version=\"1.0\"?>\r\n"
        "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
        "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body>"
        "<u:BrowseResponse xmlns:u=\"urn:schemas-upnp-org:service:ContentDirectory:1\"><Result>");
  p=ap(p,"&lt;DIDL-Lite xmlns=&quot;urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/&quot; "
        "xmlns:dc=&quot;http://purl.org/dc/elements/1.1/&quot; "
        "xmlns:upnp=&quot;urn:schemas-upnp-org:metadata-1-0/upnp/&quot; "
        "xmlns:dlna=&quot;urn:schemas-dlna-org:metadata-1-0/&quot;&gt;");
  if(objid<0||objid>=g_nnode) objid=0;
  if(meta){                                    /* BrowseMetadata: nóðan sjálf */
    if(N[objid].is_dir) p=didl_container(p,objid); else p=didl_item(p,objid,objid,0);
    num=1; total=1;
  } else {                                     /* BrowseDirectChildren: sýnileg börn, röðuð */
    static int kid[4096],kflat[4096]; static u8 kfile[4096]; int nk=0;
    for(int i=0;i<g_nnode && nk<4096;i++){
      if(N[i].parent!=objid || !child_visible(i)) continue;
      if(N[i].is_dir){ int ft=flatten_target(i);
        if(ft>=0){ kid[nk]=i; kflat[nk]=ft; kfile[nk]=1; }      /* flött mynd -> item */
        else     { kid[nk]=i; kflat[nk]=-1; kfile[nk]=0; } }    /* container */
      else       { kid[nk]=i; kflat[nk]=-1; kfile[nk]=1; }      /* skrá */
      nk++;
    }
    /* röðun: möppur fyrst, svo natural á nafni */
    for(int a=1;a<nk;a++){ int ki=kid[a],kf=kflat[a]; u8 kb=kfile[a]; int b=a-1;
      while(b>=0){ int cmp = (kfile[b]!=kb) ? (kfile[b]>kb?1:-1) : nat_cmp(N[kid[b]].name,N[ki].name);
        if(cmp>0){ kid[b+1]=kid[b]; kflat[b+1]=kflat[b]; kfile[b+1]=kfile[b]; b--; } else break; }
      kid[b+1]=ki; kflat[b+1]=kf; kfile[b+1]=kb; }
    total=nk;
    if(count<=0)count=1<<30;
    int idx=0;
    for(int e=0;e<nk;e++){
      if(idx<start){ idx++; continue; }
      if(num>=count) break;
      if((p-x) > (long)sizeof(x)-2200) break;  /* öryggi -> sjónvarp blaðar */
      if(kfile[e]){ if(kflat[e]>=0) p=didl_item(p,kflat[e],kid[e],1); else p=didl_item(p,kid[e],kid[e],0); }
      else p=didl_container(p,kid[e]);
      num++; idx++;
    }
  }
  p=ap(p,"&lt;/DIDL-Lite&gt;</Result><NumberReturned>"); p=ap_int(p,num);
  p=ap(p,"</NumberReturned><TotalMatches>"); p=ap_int(p,total);
  p=ap(p,"</TotalMatches><UpdateID>1</UpdateID></u:BrowseResponse></s:Body></s:Envelope>");
  resp_body(c,"text/xml; charset=\"utf-8\"",x,p-x);
}

static void send_soap_str(struct client*c,const char*action,const char*svc,const char*inner){
  static char x[2048]; char*p=x;
  p=ap(p,"<?xml version=\"1.0\"?>\r\n"
        "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
        "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:");
  p=ap(p,action); p=ap(p,"Response xmlns:u=\"urn:schemas-upnp-org:service:"); p=ap(p,svc);
  p=ap(p,":1\">"); p=ap(p,inner); p=ap(p,"</u:"); p=ap(p,action);
  p=ap(p,"Response></s:Body></s:Envelope>");
  resp_body(c,"text/xml; charset=\"utf-8\"",x,p-x);
}

/* streyma skrá af slóð með Range, byggja haus í c->out, state=ST_STREAM.
   is_art=1 -> JPEG (Interactive), annars vídeó/hljóð (Streaming). */
static void serve_path(struct client*c,const char*path,const char*mime,int is_art,
                       u64 rstart,u64 rend_incl,int has_range){
  long fd=sys_open(path,O_RDONLY|O_LARGEFILE,0);
  if(fd<0){ resp_simple(c,"404 Not Found",0); return; }
  u64 sz=0; sys_llseek((u32)fd,0,0,&sz,SEEK_END);
  if(sz==0){ sys_close(fd); resp_simple(c,"404 Not Found",0); return; }
  if(!has_range){ rstart=0; rend_incl=sz-1; }
  if(rend_incl>=sz) rend_incl=sz-1;
  if(rstart>=sz){ sys_close(fd); resp_simple(c,"416 Requested Range Not Satisfiable",0); return; }
  u64 clen=rend_incl-rstart+1;
  { u64 res=0; sys_llseek((u32)fd,(u32)(rstart>>32),(u32)(rstart&0xffffffffULL),&res,SEEK_SET); }
  c->filefd=fd; c->fpos=rstart; c->fend=rend_incl+1;
  char*p=c->out;
  p=ap(p, has_range? "HTTP/1.1 206 Partial Content\r\n" : "HTTP/1.1 200 OK\r\n");
  p=ap(p,"Content-Type: "); p=ap(p,mime);
  p=ap(p,"\r\nContent-Length: "); p=ap_u64(p,clen);
  if(has_range){ p=ap(p,"\r\nContent-Range: bytes "); p=ap_u64(p,rstart);
    *p++='-'; p=ap_u64(p,rend_incl); *p++='/'; p=ap_u64(p,sz); }
  p=ap(p,"\r\nAccept-Ranges: bytes\r\n");
  if(is_art) p=ap(p,"transferMode.dlna.org: Interactive\r\ncontentFeatures.dlna.org: "
      "DLNA.ORG_PN=JPEG_SM;DLNA.ORG_OP=00;DLNA.ORG_CI=0;DLNA.ORG_FLAGS=00D00000000000000000000000000000\r\n");
  else       p=ap(p,"transferMode.dlna.org: Streaming\r\ncontentFeatures.dlna.org: "DLNA_FLAGS"\r\n");
  p=ap(p,"Connection: close\r\n\r\n");
  c->out_len=p-c->out; c->out_sent=0; c->state=ST_STREAM;
  if(c->is_head){ c->fpos=c->fend; }
}

/* =======================================================================
 * Beiðnar-vinnsla
 * ===================================================================== */
/* finnur haus-gildi (ci), skilar bendi á fyrsta staf gildis eða 0 */
static const char* hdr(const char*req,long len,const char*name){
  /* Match the header name only at the START OF A LINE, so e.g. "ST:" is not
   * found inside "HOST:" (the HOST header precedes ST in every M-SEARCH, which
   * made ssdp ST-parsing pick up the HOST value and never reply). */
  long nl=slen(name);
  for(long i=0;i+nl<=len;i++){
    if((i==0 || req[i-1]=='\n') && sncmp_ci(req+i,name,nl)==0){
      const char*h=req+i+nl;
      while(*h==' '||*h=='\t')h++;
      return h;
    }
  }
  return 0;
}
static void process(struct client*c){
  char*req=c->in; long len=c->in_len;
  /* aðferð */
  int is_get=!sncmp_ci(req,"GET ",4);
  int is_head=!sncmp_ci(req,"HEAD ",5);
  int is_post=!sncmp_ci(req,"POST ",5);
  int is_sub=!sncmp_ci(req,"SUBSCRIBE ",10) || !sncmp_ci(req,"UNSUBSCRIBE ",12);
  c->is_head=is_head;
  /* slóð */
  const char*sp=req; while(*sp!=' '&&*sp)sp++; if(*sp)sp++;
  const char*path=sp; const char*pe=path; while(*pe!=' '&&*pe!='\r'&&*pe)pe++;
  long plen=pe-path;

  if(is_sub){ resp_simple(c,"200 OK",
      "SID: uuid:11111111-2222-3333-4444-555555555555\r\nTIMEOUT: Second-1800\r\n"); return; }

  if(is_get||is_head){
    if(plen>=12 && !sncmp_ci(path,"/rootDesc.xml",13)){ send_rootdesc(c);
      if(is_head){ /* skila bara haus: endurbyggja sem 200 með Content-Length en engin bufi */ }
      return; }
    if(!sncmp_ci(path,"/cds.xml",8)){ resp_body(c,"text/xml",CDS_SCPD,slen(CDS_SCPD)); return; }
    if(!sncmp_ci(path,"/cms.xml",8)){ resp_body(c,"text/xml",CMS_SCPD,slen(CMS_SCPD)); return; }
    if(!sncmp_ci(path,"/media/",7) || !sncmp_ci(path,"/art/",5)){
      int art = path[1]=='a'||path[1]=='A';
      int id=p_int(path + (art?5:7));
      if(id<0||id>=g_nnode||N[id].is_dir){ resp_simple(c,"404 Not Found",0); return; }
      const char*r=hdr(req,len,"Range:"); u64 rs=0,re=~0ULL; int has=0;
      if(r){ const char*eq=r; while(*eq&&*eq!='=')eq++; if(*eq=='='){eq++;
        rs=p_u64(eq); const char*dash=eq; while(*dash&&*dash!='-')dash++;
        if(*dash=='-'&&*(dash+1)>='0'&&*(dash+1)<='9') re=p_u64(dash+1);
        has=1; } }               /* re=~0 => 'til enda' (serve_path klemmir við size) */
      static char path2[1300];
      if(art){ if(!poster_path(id,path2)){ resp_simple(c,"404 Not Found",0); return; }
               serve_path(c,path2,"image/jpeg",1,rs,re,has); }
      else   { node_path(id,path2); serve_path(c,path2,N[id].mime,0,rs,re,has); }
      return;
    }
    resp_simple(c,"404 Not Found",0); return;
  }

  if(is_post){
    const char*body=sstr_cin(req,len,"\r\n\r\n"); if(body)body+=4; else body=req+len;
    long blen=len-(body-req);
    if(!sncmp_ci(path,"/ctl/ContentDir",15)){
      if(sstr_cin(body,blen,":Browse") || sstr_cin(body,blen,"<Browse")){
        const char*oid=sstr_cin(body,blen,"ObjectID"); int id=0;
        if(oid){ const char*g=oid; while(*g&&*g!='>')g++; if(*g=='>')g++; id=p_int(g); }
        int meta = sstr_cin(body,blen,"BrowseMetadata")?1:0;
        const char*si=sstr_cin(body,blen,"StartingIndex"); int start=0;
        if(si){const char*g=si;while(*g&&*g!='>')g++;if(*g=='>')g++;start=p_int(g);}
        const char*rc=sstr_cin(body,blen,"RequestedCount"); int count=0;
        if(rc){const char*g=rc;while(*g&&*g!='>')g++;if(*g=='>')g++;count=p_int(g);}
        send_browse(c,id,meta,start,count);
        return;
      }
      if(sstr_cin(body,blen,"GetSystemUpdateID")){ send_soap_str(c,"GetSystemUpdateID","ContentDirectory","<Id>1</Id>"); return; }
      if(sstr_cin(body,blen,"GetSearchCapabilities")){ send_soap_str(c,"GetSearchCapabilities","ContentDirectory","<SearchCaps></SearchCaps>"); return; }
      if(sstr_cin(body,blen,"GetSortCapabilities")){ send_soap_str(c,"GetSortCapabilities","ContentDirectory","<SortCaps></SortCaps>"); return; }
      resp_simple(c,"200 OK",0); return;
    }
    if(!sncmp_ci(path,"/ctl/ConnMgr",12)){
      if(sstr_cin(body,blen,"GetProtocolInfo")){
        send_soap_str(c,"GetProtocolInfo","ConnectionManager",
          "<Source>http-get:*:video/x-matroska:*,http-get:*:video/mp4:*,"
          "http-get:*:video/x-msvideo:*,http-get:*:video/vnd.dlna.mpeg-tts:*,"
          "http-get:*:video/mpeg:*,http-get:*:video/quicktime:*</Source><Sink></Sink>");
        return; }
      if(sstr_cin(body,blen,"GetCurrentConnectionIDs")){
        send_soap_str(c,"GetCurrentConnectionIDs","ConnectionManager","<ConnectionIDs>0</ConnectionIDs>"); return; }
      resp_simple(c,"200 OK",0); return;
    }
    resp_simple(c,"404 Not Found",0); return;
  }
  resp_simple(c,"501 Not Implemented",0);
}

/* er beiðnin komin öll? (haus búinn; ef POST þá líka bufi skv. Content-Length) */
static int req_complete(struct client*c){
  const char*e=sstr_cin(c->in,c->in_len,"\r\n\r\n"); if(!e)return 0;
  if(!sncmp_ci(c->in,"POST ",5)){
    long hlen=(e+4)-c->in; const char*cl=hdr(c->in,c->in_len,"Content-Length:");
    long need=cl?(long)p_u64(cl):0;
    if(c->in_len < hlen+need) return 0;
  }
  return 1;
}

/* =======================================================================
 * SSDP
 * ===================================================================== */
static long g_udp;
static struct sain g_mcast;      /* 239.255.255.250:1900 */

static void ssdp_reply(struct sain*to,const char*st,int with_uuid_suffix){
  static char x[512]; char*p=x;
  p=ap(p,"HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=1800\r\nEXT:\r\nLOCATION: http://");
  p=ap(p,g_ipstr); p=ap(p,":"); p=ap_int(p,HTTP_PORT); p=ap(p,"/rootDesc.xml\r\n");
  p=ap(p,"SERVER: Linux/2.4.22 UPnP/1.0 SigmaDLNA/1.0\r\nST: "); p=ap(p,st);
  p=ap(p,"\r\nUSN: "); p=ap(p,g_uuid);
  if(with_uuid_suffix){ p=ap(p,"::"); p=ap(p,st); }
  p=ap(p,"\r\n\r\n");
  s_sendto(g_udp,x,p-x,MSG_NOSIGNAL,to,16);
}
static void ssdp_handle(char*buf,long n,struct sain*from){
  if(sncmp_ci(buf,"M-SEARCH",8)!=0) return;
  const char*st=hdr(buf,n,"ST:");
  char want[128]; int wl=0;
  if(st){ while(st[wl]&&st[wl]!='\r'&&st[wl]!='\n'&&wl<127){want[wl]=st[wl];wl++;} }
  want[wl]=0;
  int all = (wl==0) || sstr_ci(want,"ssdp:all")!=0;
  if(all || sstr_ci(want,"rootdevice")) ssdp_reply(from,"upnp:rootdevice",1);
  if(all || sstr_ci(want,"MediaServer")) ssdp_reply(from,"urn:schemas-upnp-org:device:MediaServer:1",1);
  if(all || sstr_ci(want,"ContentDirectory")) ssdp_reply(from,"urn:schemas-upnp-org:service:ContentDirectory:1",1);
  if(all || sstr_ci(want,"ConnectionManager")) ssdp_reply(from,"urn:schemas-upnp-org:service:ConnectionManager:1",1);
  if(all || sstr_ci(want,"uuid:")) ssdp_reply(from,g_uuid,0);
}
static void ssdp_notify(const char*nts){
  static const char*types[5];
  types[0]="upnp:rootdevice";
  types[1]="urn:schemas-upnp-org:device:MediaServer:1";
  types[2]="urn:schemas-upnp-org:service:ContentDirectory:1";
  types[3]="urn:schemas-upnp-org:service:ConnectionManager:1";
  types[4]=g_uuid;
  for(int i=0;i<5;i++){
    static char x[512]; char*p=x;
    p=ap(p,"NOTIFY * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nCACHE-CONTROL: max-age=1800\r\n"
          "LOCATION: http://"); p=ap(p,g_ipstr); p=ap(p,":"); p=ap_int(p,HTTP_PORT);
    p=ap(p,"/rootDesc.xml\r\nSERVER: Linux/2.4.22 UPnP/1.0 SigmaDLNA/1.0\r\nNT: ");
    p=ap(p,types[i]); p=ap(p,"\r\nNTS: "); p=ap(p,nts); p=ap(p,"\r\nUSN: "); p=ap(p,g_uuid);
    if(i<4){ p=ap(p,"::"); p=ap(p,types[i]); } p=ap(p,"\r\n\r\n");
    s_sendto(g_udp,x,p-x,MSG_NOSIGNAL,&g_mcast,16);
  }
}

/* =======================================================================
 * main
 * ===================================================================== */
void _start(void){
  for(int i=0;i<NSLOT;i++){C[i].fd=-1;C[i].filefd=-1;}

  /* TCP listen */
  long ls=s_socket(AF_INET,SOCK_STREAM,0);
  { int one=1; s_setsockopt(ls,SOL_SOCKET,SO_REUSEADDR,&one,4); }
  struct sain sa; mset(&sa,0,sizeof(sa));
  sa.fam=AF_INET; sa.port=htons16(HTTP_PORT); sa.addr=0;
  s_bind(ls,&sa,16); s_listen(ls,8); setnb(ls);

  /* eth0 IP/MAC */
  get_ifinfo(ls);
  make_uuid();
  scan_media();
  compute_has_media();

  /* UDP SSDP */
  g_udp=s_socket(AF_INET,SOCK_DGRAM,0);
  { int one=1; s_setsockopt(g_udp,SOL_SOCKET,SO_REUSEADDR,&one,4); }
  struct sain ua; mset(&ua,0,sizeof(ua));
  ua.fam=AF_INET; ua.port=htons16(1900); ua.addr=0;   /* INADDR_ANY! */
  s_bind(g_udp,&ua,16);
  /* join multicast á eth0 */
  { u32 mreq[2]; mreq[0]=(239)|(255<<8)|(255<<16)|((u32)250<<24); mreq[1]=g_ip;
    s_setsockopt(g_udp,IPPROTO_IP,IP_ADD_MEMBERSHIP,mreq,8);
    s_setsockopt(g_udp,IPPROTO_IP,IP_MULTICAST_IF,&g_ip,4);
    int ttl=4; s_setsockopt(g_udp,IPPROTO_IP,IP_MULTICAST_TTL,&ttl,4); }
  setnb(g_udp);
  mset(&g_mcast,0,sizeof(g_mcast));
  g_mcast.fam=AF_INET; g_mcast.port=htons16(1900);
  g_mcast.addr=(239)|(255<<8)|(255<<16)|((u32)250<<24);

  ssdp_notify("ssdp:alive");
  int tick=0;

  for(;;){
    fdset rf,wf; FZ(&rf); FZ(&wf);
    int mx=ls>g_udp?ls:g_udp;
    FS(&rf,ls); FS(&rf,g_udp);
    for(int i=0;i<NSLOT;i++) if(C[i].used){
      if(C[i].state==ST_READ) FS(&rf,C[i].fd);
      else FS(&wf,C[i].fd);
      if(C[i].fd>mx)mx=C[i].fd;
    }
    long tv[2]; tv[0]=2; tv[1]=0;
    long r=sys_newselect(mx+1,&rf,&wf,0,tv);
    if(r<0) continue;
    if(r==0){ if(++tick>=15){ tick=0; ssdp_notify("ssdp:alive"); } continue; }

    /* nýjar TCP tengingar */
    if(FI(&rf,ls)){
      for(;;){ long cfd=s_accept(ls); if(cfd<0)break;
        setnb(cfd); if(!cl_alloc(cfd)) sys_close(cfd); }
    }
    /* SSDP */
    if(FI(&rf,g_udp)){
      static char ub[2048]; struct sain from; mset(&from,0,sizeof(from));
      int fl=16;
      long n=s_recvfrom(g_udp,ub,sizeof(ub)-1,0,&from,&fl);
      if(n>0){ ub[n]=0; ssdp_handle(ub,n,&from); }
    }
    /* clients */
    for(int i=0;i<NSLOT;i++){ struct client*c=&C[i]; if(!c->used)continue;
      if(c->state==ST_READ && FI(&rf,c->fd)){
        long n=sys_read(c->fd,c->in+c->in_len,INBUF-1-c->in_len);
        if(n==0){ cl_close(c); continue; }
        if(n<0){ if(-n==EAGAIN)continue; cl_close(c); continue; }
        c->in_len+=n; c->in[c->in_len]=0;
        if(c->in_len>=INBUF-1){ cl_close(c); continue; }
        if(req_complete(c)) process(c);
      }
      else if((c->state==ST_SEND||c->state==ST_STREAM) && FI(&wf,c->fd)){
        /* senda núverandi bufi */
        if(c->out_sent<c->out_len){
          long n=s_send(c->fd,c->out+c->out_sent,c->out_len-c->out_sent,MSG_NOSIGNAL);
          if(n<0){ if(-n==EAGAIN)continue; cl_close(c); continue; }
          c->out_sent+=n;
        }
        if(c->out_sent>=c->out_len){
          if(c->state==ST_SEND){ cl_close(c); continue; }
          /* ST_STREAM: næsti bútur */
          if(c->fpos>=c->fend){ cl_close(c); continue; }
          u64 left=c->fend-c->fpos; long want=left>OUTBUF?OUTBUF:(long)left;
          long n=sys_read(c->filefd,c->out,want);
          if(n<=0){ cl_close(c); continue; }
          c->out_len=n; c->out_sent=0; c->fpos+=n;
        }
      }
    }
  }
}
