#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <algorithm>
using std::min; using std::max;
#include <gdiplus.h>
#include <string>
#include <vector>
#include <random>
#include <thread>
#include <cstdio>
#include <cmath>
using namespace Gdiplus; using std::wstring;
struct mpv_handle; struct Ev{int id,err;unsigned long long u;void*data;};
static mpv_handle*(*m_create)(); static int(*m_init)(mpv_handle*);
static int(*m_opt)(mpv_handle*,const char*,const char*);
static int(*m_cmd)(mpv_handle*,const char**);
static int(*m_set)(mpv_handle*,const char*,const char*);
static char*(*m_get)(mpv_handle*,const char*);
static void(*m_free)(void*); static Ev*(*m_wait)(mpv_handle*,double);
static mpv_handle*mp; static HWND win;
static std::vector<wstring> list; static int cur=-1,rep=0,vol=80,drag=0,hot=0,scroll=0,fails=0;
static bool shuffle=false,paused=false,dark=true,showList=false,typing=false;
static double spd=1,pos=0,dur=0; static float S=1; static wstring title,artist,typed; static Bitmap*cover=0;
static std::mt19937 rng(GetTickCount());
enum{NONE,SHUF,PREV,PLAY,NEXT,REP,MUTE,VOL,OPEN,FOLDER,LIST,MENU,S025,S05,S1,S2,S3,CUSTOM,SEEK,NB};
static RectF R[NB]; static const double SP[5]={0.25,0.5,1,2,3};
#define WM_FOUND (WM_APP+1)
static std::string u8(const wstring&w){int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,0,0,0,0);std::string s(n,0);WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,&s[0],n,0,0);s.resize(n-1);return s;}
static wstring wide(const char*s){int n=MultiByteToWideChar(CP_UTF8,0,s,-1,0,0);wstring w(n,0);MultiByteToWideChar(CP_UTF8,0,s,-1,&w[0],n);w.resize(n-1);return w;}
static std::string prop(const char*n){char*p=m_get(mp,n);std::string s=p?p:"";if(p)m_free(p);return s;}
static void cmd(const char*a,const char*b=0){const char*v[]={a,b,0};m_cmd(mp,v);}
static void redraw(){InvalidateRect(win,0,FALSE);}
static wstring base(const wstring&p){return p.substr(p.find_last_of(L"\\/")+1);}
static bool isAudio(const wstring&p){size_t d=p.find_last_of(L'.');if(d==wstring::npos)return false;wstring e=p.substr(d)+L".";for(auto&c:e)c=towlower(c);
 return wstring(L".mp3.flac.wav.ogg.opus.m4a.aac.wma.aiff.aif.ape.wv.mka.alac.mid.ac3.dts.").find(e)!=wstring::npos;}
static void loadCover(const wstring&p){delete cover;cover=0;IShellItemImageFactory*f=0;
 if(FAILED(SHCreateItemFromParsingName(p.c_str(),0,IID_PPV_ARGS(&f))))return;HBITMAP h=0;SIZE z={512,512};
 if(SUCCEEDED(f->GetImage(z,SIIGBF_THUMBNAILONLY,&h))){Bitmap*b=Bitmap::FromHBITMAP(h,0);cover=b;DeleteObject(h);}f->Release();}
static void play(int i){if(list.empty())return;cur=(i+(int)list.size())%(int)list.size();std::string s=u8(list[cur]);
 const char*v[]={"loadfile",s.c_str(),0};m_cmd(mp,v);m_set(mp,"pause","no");paused=false;pos=dur=0;title=base(list[cur]);artist=L"";loadCover(list[cur]);SetWindowTextW(win,title.c_str());redraw();}
static void next(int dir){int n=list.size();if(!n)return;if(shuffle&&n>1){int j;do j=rng()%n;while(j==cur);play(j);}else play(cur+dir);}
static void ended(){if(rep==2)play(cur);else if(rep==1||shuffle||cur+1<(int)list.size())next(1);else{paused=true;redraw();}}
static void scan(const wstring&d,std::vector<wstring>&out){WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW((d+L"\\*").c_str(),&f);if(h==INVALID_HANDLE_VALUE)return;
 do{wstring n=f.cFileName;if(n==L"."||n==L"..")continue;wstring p=d+L"\\"+n;
  if(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){if(!(f.dwFileAttributes&(FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_REPARSE_POINT)))scan(p,out);}
  else if(isAudio(n))out.push_back(p);}while(FindNextFileW(h,&f));FindClose(h);}
static void add(const std::vector<wstring>&paths,bool replace){if(replace){list.clear();cur=-1;cmd("stop");}
 std::thread([paths]{auto*out=new std::vector<wstring>;for(auto p:paths){wchar_t full[2048];GetFullPathNameW(p.c_str(),2048,full,0);p=full;
   DWORD a=GetFileAttributesW(p.c_str());if(a==INVALID_FILE_ATTRIBUTES)continue;
   if(a&FILE_ATTRIBUTE_DIRECTORY){while(!p.empty()&&p.back()==L'\\')p.pop_back();std::vector<wstring>v;scan(p,v);std::sort(v.begin(),v.end());out->insert(out->end(),v.begin(),v.end());}
   else out->push_back(p);}
  PostMessageW(win,WM_FOUND,0,(LPARAM)out);}).detach();}
static void openFiles(){std::vector<wchar_t>b(65536,0);OPENFILENAMEW o={sizeof(o)};o.hwndOwner=win;o.lpstrFile=b.data();o.nMaxFile=b.size();o.lpstrFilter=L"Tous les fichiers\0*.*\0";o.Flags=OFN_EXPLORER|OFN_ALLOWMULTISELECT|OFN_FILEMUSTEXIST;
 if(!GetOpenFileNameW(&o))return;std::vector<wstring>v;wchar_t*p=b.data();wstring first=p;p+=first.size()+1;if(!*p)v.push_back(first);else for(;*p;p+=wcslen(p)+1)v.push_back(first+L"\\"+p);add(v,true);}
static void openFolder(){BROWSEINFOW bi={};bi.hwndOwner=win;bi.ulFlags=BIF_NEWDIALOGSTYLE|BIF_RETURNONLYFSDIRS;bi.lpszTitle=L"Dossier ou disque de musique";
 PIDLIST_ABSOLUTE id=SHBrowseForFolderW(&bi);wchar_t p[MAX_PATH];if(id&&SHGetPathFromIDListW(id,p))add({p},true);CoTaskMemFree(id);}
static void reg(const wstring&k,const wchar_t*name,const wstring&v){RegSetKeyValueW(HKEY_CURRENT_USER,k.c_str(),name,REG_SZ,v.c_str(),(v.size()+1)*2);}
static void contextMenu(){const wstring C=L"Software\\Classes\\",A=C+L"Applications\\AZzureAudio.exe",D=C+L"Drive\\shell\\AZzureAudio",F=C+L"Directory\\shell\\AZzureAudio";
 HKEY k;if(!RegOpenKeyExW(HKEY_LOCAL_MACHINE,D.c_str(),0,KEY_READ,&k)){RegCloseKey(k);MessageBoxW(win,L"Déjà intégré par l'installeur. Pour le retirer, désinstalle AZzureAudio.",L"AZzureAudio",0);return;}
 if(!RegOpenKeyExW(HKEY_CURRENT_USER,D.c_str(),0,KEY_READ,&k)){RegCloseKey(k);for(auto&x:{A,D,F})RegDeleteTreeW(HKEY_CURRENT_USER,x.c_str());MessageBoxW(win,L"AZzureAudio retiré du clic droit.",L"AZzureAudio",0);}
 else{wchar_t e[MAX_PATH];GetModuleFileNameW(0,e,MAX_PATH);wstring q=L"\""+wstring(e)+L"\" ";
  for(auto&x:{D,F}){reg(x,0,L"Exécuter avec AZzureAudio");reg(x,L"Icon",e);reg(x+L"\\command",0,q+L"\"%1\\.\"");}
  reg(A+L"\\shell\\open\\command",0,q+L"\"%1\"");MessageBoxW(win,L"Ajouté : clic droit sur un disque ou un dossier, et « Ouvrir avec ».\nClique à nouveau sur ce bouton pour le retirer.",L"AZzureAudio",0);}
 SHChangeNotify(SHCNE_ASSOCCHANGED,0,0,0);}
static void theme(){DWORD light=0,n=4;RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,0,&light,&n);
 dark=!light;BOOL d=dark;DwmSetWindowAttribute(win,20,&d,4);int t=3;DwmSetWindowAttribute(win,38,&t,4);MARGINS m={-1,-1,-1,-1};DwmExtendFrameIntoClientArea(win,&m);redraw();}
static void size(){RECT r={0,0,(LONG)(380*S),(LONG)((showList?680:428)*S)};AdjustWindowRect(&r,GetWindowLong(win,GWL_STYLE),FALSE);
 SetWindowPos(win,0,0,0,r.right-r.left,r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER);}
static void layout(){auto rc=[](float x,float y,float w,float h){return RectF(x*S,y*S,w*S,h*S);};
 R[SEEK]=rc(62,252,256,24);R[SHUF]=rc(40,286,40,40);R[PREV]=rc(100,286,40,40);R[PLAY]=rc(164,280,52,52);R[NEXT]=rc(240,286,40,40);R[REP]=rc(300,286,40,40);
 for(int i=0;i<5;i++)R[S025+i]=rc(19+i*52,342,48,28);R[CUSTOM]=rc(281,342,80,28);
 R[MUTE]=rc(14,380,36,36);R[VOL]=rc(56,384,140,28);R[OPEN]=rc(206,380,36,36);R[FOLDER]=rc(248,380,36,36);R[LIST]=rc(290,380,36,36);R[MENU]=rc(332,380,36,36);}
static void pill(Graphics&g,RectF r,Color c){GraphicsPath p;float d=min(14*S,r.Height);
 p.AddArc(r.X,r.Y,d,d,180,90);p.AddArc(r.GetRight()-d,r.Y,d,d,270,90);p.AddArc(r.GetRight()-d,r.GetBottom()-d,d,d,0,90);p.AddArc(r.X,r.GetBottom()-d,d,d,90,90);p.CloseFigure();SolidBrush b(c);g.FillPath(&b,&p);}
static void text(Graphics&g,const wstring&t,RectF r,float sz,Color c,const wchar_t*font=L"Segoe UI",bool left=false){
 FontFamily ff(font);Font f(&ff,sz*S,FontStyleRegular,UnitPixel);SolidBrush b(c);StringFormat sf;sf.SetAlignment(left?StringAlignmentNear:StringAlignmentCenter);sf.SetLineAlignment(StringAlignmentCenter);sf.SetFormatFlags(StringFormatFlagsNoWrap);sf.SetTrimming(StringTrimmingEllipsisCharacter);g.DrawString(t.c_str(),-1,&f,r,&sf,&b);}
static void slider(Graphics&g,RectF r,double v,Color track,Color acc){float y=r.Y+r.Height/2,x=r.X+r.Width*(float)v;pill(g,RectF(r.X,y-2*S,r.Width,4*S),track);if(x-r.X>1)pill(g,RectF(r.X,y-2*S,x-r.X,4*S),acc);SolidBrush a(acc);g.FillEllipse(&a,x-7*S,y-7*S,14*S,14*S);}
static wstring tm_(double t){int s=(int)t;wchar_t b[32];swprintf(b,32,L"%d:%02d",s/60,s%60);return b;}
static int rows(){return (int)((680-432)/28);}
static void paint(HDC dc){RECT r;GetClientRect(win,&r);HDC mem;BP_PAINTPARAMS pp={sizeof(pp)};pp.dwFlags=BPPF_ERASE;
 HPAINTBUFFER pb=BeginBufferedPaint(dc,&r,BPBF_TOPDOWNDIB,&pp,&mem);if(!pb)return;
 {Graphics g(mem);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
 DWORD a=0xff0078d4;BOOL op;DwmGetColorizationColor(&a,&op);Color acc(255,(a>>16)&255,(a>>8)&255,a&255),white(255,255,255,255);
 int v=dark?255:0,f=dark?245:25;Color fg(255,f,f,f),sub(170,v,v,v),track(60,v,v,v),card(dark?22:110,255,255,255),hover(40,v,v,v);const wchar_t*I=L"Segoe Fluent Icons";
 RectF art(95*S,12*S,190*S,190*S);pill(g,art,card);
 if(cover){float w=cover->GetWidth(),h=cover->GetHeight(),k=min(art.Width/w,art.Height/h);g.DrawImage(cover,RectF(art.X+(art.Width-w*k)/2,art.Y+(art.Height-h*k)/2,w*k,h*k));}else text(g,L"\uE8D6",art,64,acc,I);
 text(g,cur<0?L"AZzureAudio":title,RectF(16*S,208*S,348*S,26*S),17,fg);text(g,cur<0?L"Glisse ta musique ici":artist,RectF(16*S,232*S,348*S,20*S),13,sub);
 text(g,tm_(pos),RectF(8*S,252*S,50*S,24*S),12,sub);text(g,tm_(dur),RectF(322*S,252*S,50*S,24*S),12,sub);slider(g,R[SEEK],dur>0?min(1.0,pos/dur):0,track,acc);
 struct{int id;const wchar_t*s;bool on;}b[]={{SHUF,L"\uE8B1",shuffle},{PREV,L"\uE892",0},{PLAY,paused||cur<0?L"\uE768":L"\uE769",1},{NEXT,L"\uE893",0},{REP,rep==2?L"\uE8ED":L"\uE8EE",rep>0},
  {MUTE,vol?L"\uE767":L"\uE74F",0},{OPEN,L"\uE8E5",0},{FOLDER,L"\uE838",0},{LIST,L"\uE8FD",showList},{MENU,L"\uE712",0}};
 for(auto&x:b){if(x.on)pill(g,R[x.id],acc);else if(hot==x.id)pill(g,R[x.id],hover);text(g,x.s,R[x.id],16,x.on?white:fg,I);}
 const wchar_t*sp[]={L"0.25x",L"0.5x",L"1x",L"2x",L"3x"};for(int i=0;i<5;i++){bool on=fabs(spd-SP[i])<0.001;pill(g,R[S025+i],on?acc:hot==S025+i?hover:card);text(g,sp[i],R[S025+i],12,on?white:fg);}
 wchar_t s[32];swprintf(s,32,L"%.2fx",spd);pill(g,R[CUSTOM],typing?acc:track);text(g,typing?typed+L"|":wstring(s),R[CUSTOM],12,typing?white:fg);
 slider(g,R[VOL],vol/100.0,track,acc);
 if(showList)for(int i=0;i<rows()&&scroll+i<(int)list.size();i++){int n=scroll+i;RectF q(14*S,(428+i*28)*S,352*S,26*S);if(n==cur)pill(g,q,acc);
  text(g,std::to_wstring(n+1)+L".  "+base(list[n]),q,12,n==cur?white:fg,L"Segoe UI",true);}
 }EndBufferedPaint(pb,TRUE);}
static void setVol(int v){vol=max(0,min(100,v));m_set(mp,"volume",std::to_string(vol).c_str());m_set(mp,"mute","no");redraw();}
static void setSpeed(double v){spd=max(0.1,min(16.0,v));m_set(mp,"speed",std::to_string(spd).c_str());redraw();}
static void slide(float x){double v=(x-R[drag].X)/R[drag].Width;v=max(0.0,min(1.0,v));if(drag==VOL)setVol((int)(v*100+.5));else if(cur>=0&&dur>0){pos=v*dur;const char*c[]={"seek",0,"absolute",0};std::string p=std::to_string(pos);c[1]=p.c_str();m_cmd(mp,c);redraw();}}
static void toggle(){if(cur<0)openFiles();else if(prop("idle-active")=="yes")play(cur);else cmd("cycle","pause");}
static void click(int id){switch(id){case SHUF:shuffle=!shuffle;break;case PREV:if(pos>3)play(cur);else next(-1);break;case PLAY:toggle();break;case NEXT:next(1);break;case REP:rep=(rep+1)%3;break;
 case MUTE:{static int old=80;if(vol){old=vol;setVol(0);}else setVol(old);}break;case OPEN:openFiles();break;case FOLDER:openFolder();break;case LIST:showList=!showList;size();break;case MENU:contextMenu();break;
 case CUSTOM:typing=true;typed.clear();break;default:if(id>=S025&&id<=S3)setSpeed(SP[id-S025]);}redraw();}
static int hit(float x,float y){for(int i=1;i<NB;i++)if(R[i].Contains(x,y))return i;return 0;}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){float x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
 switch(m){
 case WM_PAINT:{PAINTSTRUCT ps;HDC d=BeginPaint(h,&ps);paint(d);EndPaint(h,&ps);return 0;}
 case WM_ERASEBKGND:return 1;
 case WM_SETTINGCHANGE:case WM_DWMCOLORIZATIONCOLORCHANGED:theme();return 0;
 case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:{int id=hit(x,y);typing=false;if(id==SEEK||id==VOL){drag=id;SetCapture(h);slide(x);}else if(id)click(id);
  else if(m==WM_LBUTTONDBLCLK&&showList&&y>=428*S){int n=scroll+(int)((y/S-428)/28);if(n<(int)list.size())play(n);}redraw();return 0;}
 case WM_MOUSEMOVE:if(drag==VOL)slide(x);else if(drag==SEEK)slide(x);else if(hit(x,y)!=hot){hot=hit(x,y);redraw();}return 0;
 case WM_LBUTTONUP:if(drag){drag=0;ReleaseCapture();}return 0;
 case WM_MOUSEWHEEL:{POINT p={(LONG)x,(LONG)y};ScreenToClient(h,&p);int d=GET_WHEEL_DELTA_WPARAM(w)>0?1:-1;
  if(showList&&p.y>=428*S){scroll=max(0,min((int)list.size()-rows(),scroll-d*3));redraw();}else if(hit(p.x,p.y)==CUSTOM)setSpeed(spd+d*0.05);else setVol(vol+d*5);return 0;}
 case WM_CHAR:if(typing){wchar_t c=w;if(iswdigit(c)||c=='.'||c==','){if(typed.size()<5)typed+=c==','?L'.':c;}else if(c==8&&!typed.empty())typed.pop_back();else if(c==13){double v=_wtof(typed.c_str());typing=false;if(v>0)setSpeed(v);}else if(c==27)typing=false;redraw();}
  else if(w==' ')toggle();else if(w=='o')openFiles();else if(w=='l')click(LIST);else if(w=='r')click(REP);return 0;
 case WM_KEYDOWN:if(w==VK_LEFT)cmd("seek","-5");if(w==VK_RIGHT)cmd("seek","5");if(w==VK_UP)setVol(vol+5);if(w==VK_DOWN)setVol(vol-5);return 0;
 case WM_HOTKEY:if(w==1)toggle();if(w==2)next(1);if(w==3)next(-1);return 0;
 case WM_TIMER:{for(Ev*e;(e=m_wait(mp,0))&&e->id;){if(e->id==7&&e->data){int why=*(int*)e->data;if(why==0){fails=0;ended();}else if(why==4&&++fails<(int)list.size())next(1);}}
  if(cur>=0){if(!drag)pos=atof(prop("time-pos").c_str());dur=atof(prop("duration").c_str());paused=prop("pause")=="yes"||prop("idle-active")=="yes";
   std::string t=prop("metadata/by-key/title"),a=prop("metadata/by-key/artist");if(!t.empty())title=wide(t.c_str());if(!a.empty())artist=wide(a.c_str());redraw();}return 0;}
 case WM_FOUND:{auto*v=(std::vector<wstring>*)l;bool start=cur<0;int first=list.size();list.insert(list.end(),v->begin(),v->end());delete v;if(start&&first<(int)list.size()){scroll=0;play(first);}redraw();return 0;}
 case WM_COPYDATA:{auto*c=(COPYDATASTRUCT*)l;add({(wchar_t*)c->lpData},false);if(IsIconic(h))ShowWindow(h,SW_RESTORE);SetForegroundWindow(h);return TRUE;}
 case WM_DROPFILES:{HDROP d=(HDROP)w;std::vector<wstring>v;int n=DragQueryFileW(d,-1,0,0);for(int i=0;i<n;i++){wchar_t f[2048];DragQueryFileW(d,i,f,2048);v.push_back(f);}DragFinish(d);add(v,true);return 0;}
 case WM_DESTROY:PostQuitMessage(0);return 0;}
 return DefWindowProcW(h,m,w,l);}
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,PWSTR,int show){
 int argc;LPWSTR*argv=CommandLineToArgvW(GetCommandLineW(),&argc);std::vector<wstring>args(argv+1,argv+argc);
 CreateMutexW(0,TRUE,L"AZzureAudioSingle");
 if(GetLastError()==ERROR_ALREADY_EXISTS){HWND o=0;for(int i=0;i<50&&!(o=FindWindowW(L"AZzureAudio",0));i++)Sleep(100);
  if(o){AllowSetForegroundWindow(ASFW_ANY);for(auto&a:args){wchar_t f[2048];GetFullPathNameW(a.c_str(),2048,f,0);COPYDATASTRUCT c={0,(DWORD)((wcslen(f)+1)*2),f};SendMessageW(o,WM_COPYDATA,0,(LPARAM)&c);}}return 0;}
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);CoInitializeEx(0,COINIT_APARTMENTTHREADED);
 HMODULE d=LoadLibraryW(L"libmpv-2.dll");if(!d){MessageBoxW(0,L"libmpv-2.dll doit être à côté de AZzureAudio.exe.",L"AZzureAudio",MB_ICONERROR);return 1;}
 #define F_(v,n) v=reinterpret_cast<decltype(v)>(GetProcAddress(d,n))
 F_(m_create,"mpv_create");F_(m_init,"mpv_initialize");F_(m_opt,"mpv_set_option_string");F_(m_cmd,"mpv_command");F_(m_set,"mpv_set_property_string");F_(m_get,"mpv_get_property_string");F_(m_free,"mpv_free");F_(m_wait,"mpv_wait_event");
 mp=m_create();const char*o[][2]={{"vid","no"},{"audio-display","no"},{"idle","yes"},{"sid","no"},{"volume","80"}};for(auto&x:o)m_opt(mp,x[0],x[1]);
 if(m_init(mp)<0)return 1;
 GdiplusStartupInput gi;ULONG_PTR tok;GdiplusStartup(&tok,&gi,0);BufferedPaintInit();S=GetDpiForSystem()/96.f;layout();
 WNDCLASSW c={};c.style=CS_DBLCLKS;c.lpfnWndProc=proc;c.hInstance=hi;c.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1));c.lpszClassName=L"AZzureAudio";c.hCursor=LoadCursor(0,IDC_ARROW);c.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);RegisterClassW(&c);
 win=CreateWindowW(L"AZzureAudio",L"AZzureAudio",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,400,500,0,0,hi,0);
 size();theme();DragAcceptFiles(win,TRUE);SetTimer(win,1,250,0);RegisterHotKey(win,1,0,VK_MEDIA_PLAY_PAUSE);RegisterHotKey(win,2,0,VK_MEDIA_NEXT_TRACK);RegisterHotKey(win,3,0,VK_MEDIA_PREV_TRACK);
 ShowWindow(win,show);if(!args.empty())add(args,true);
 MSG g;while(GetMessageW(&g,0,0,0)>0){TranslateMessage(&g);DispatchMessageW(&g);}return 0;}
