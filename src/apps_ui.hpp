// Separate modal rule selector. The gesture pane continues to use the global editor.
static HWND appFields[5]{}, appEnabled,appInherit, appCategoryBox;
static Rule appDraft;
static bool appDialogDone=false,appDialogOK=false,appDialogExclusion=false;
static bool appDialogLive=false,appDialogReady=false,appDialogSaving=false;
static const W* appMatchInstruction=nullptr;
static HWND appModeBox,appMatchHelp;
static int appDrag=-1;static PROC appPickOld[4]{};
static const W* appText(const W* en,const W* pt){return cfg.lang==1?pt:en;}
static HWND appGlobalCombo,appGlobalList,appGlobalAdd,appGlobalRemove;
static Records<int> appGlobalDraft;static int appGlobalCount=0;
static const W* globalBlockText(int i){static const W* const strings[][6]={
 {L"Prevent specific global gestures",L"Impedir gestos globais específicos",L"Impedir gestos globales específicos",L"Empêcher certains gestes globaux",L"Bestimmte globale Gesten verhindern",L"Impedisci gesti globali specifici"},
 {L"Add",L"Adicionar",L"Añadir",L"Ajouter",L"Hinzufügen",L"Aggiungi"},
 {L"Remove",L"Remover",L"Eliminar",L"Supprimer",L"Entfernen",L"Rimuovi"},
 {L"Select a global gesture",L"Selecionar gesto global",L"Seleccionar gesto global",L"Sélectionner un geste global",L"Globale Geste auswählen",L"Seleziona gesto globale"}
 };return strings[i][clamp(cfg.lang,0,5)];}
static bool draftBlocks(int id){for(int i=0;i<appGlobalCount;i++)if(appGlobalDraft[i]==id)return true;return false;}
static void globalGestureLabel(const Gesture&g,W* label){cp(label,g.name,200);if(*g.folder){cat(label,L" (",200);cat(label,g.folder,200);cat(label,L")",200);}}
static void refreshAppGlobalControls(){
 SendMessageW(appGlobalCombo,0x14b,0,0);SendMessageW(appGlobalList,0x184,0,0);
 SendMessageW(appGlobalCombo,0x143,0,(LP)globalBlockText(3));
 for(int i=0;i<cfg.ng;i++){const auto&g=cfg.g[i];if(g.profile)continue;W label[200];globalGestureLabel(g,label);if(draftBlocks(g.id)){int row=(int)SendMessageW(appGlobalList,0x180,0,(LP)label);if(row>=0)SendMessageW(appGlobalList,0x19a,row,g.id);}else{int row=(int)SendMessageW(appGlobalCombo,0x143,0,(LP)label);if(row>=0)SendMessageW(appGlobalCombo,0x151,row,g.id);}}
 SendMessageW(appGlobalCombo,0x14e,0,0);EnableWindow(appGlobalAdd,0);EnableWindow(appGlobalRemove,0);
}
static LR CB appPickProc(HWND h,UINT m,WP w,LP l){
 int i=GetDlgCtrlID(h)-125; if(i<0||i>3)return DefWindowProcW(h,m,w,l);
 if(m==0x201){appDrag=i;SetCapture(h);return 0;}
 if(m==0x200&&appDrag==i){auto set=(H(*)(H))GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetCursor");if(set)set(LoadCursorW(nullptr,(const W*)PTR(32515)));return 0;}
 if(m==0x202&&appDrag==i){appDrag=-1;ReleaseCapture();POINT p{};GetCursorPos(&p);HWND hit=WindowFromPoint(p);Target t=target(hit);if(t.hwnd&&t.pid!=GetCurrentProcessId()){const W* value=i==0?basename(t.exe):i==1?t.exe:i==2?t.cls:t.title;SetWindowTextW(appFields[i+1],value);if(!SendMessageW(appFields[0],0xe,0,0)&&*t.exe)SetWindowTextW(appFields[0],basename(t.exe));}return 0;}
 if(m==0x215||m==0x1f)appDrag=-1;return CallWindowProcW(appPickOld[i],h,m,w,l);
}
static bool readAppCandidate(Rule& next){
 next=appDraft;
 GetWindowTextW(appFields[0],next.name,96);GetWindowTextW(appFields[1],next.exe,260);GetWindowTextW(appFields[2],next.path,260);GetWindowTextW(appFields[3],next.cls,128);GetWindowTextW(appFields[4],next.title,128);
 next.enabled=SendMessageW(appEnabled,0xf0,0,0)==1;
 if(appDialogExclusion)next.mode=clamp((int)SendMessageW(appModeBox,0x147,0,0),0,4);
 else{next.inherit=SendMessageW(appInherit,0xf0,0,0)==1;int sel=(int)SendMessageW(appCategoryBox,0x147,0,0);int c=sel>0?(int)SendMessageW(appCategoryBox,0x150,sel,0):-1;cp(next.folder,c>=0&&c<cfg.nc?cfg.categories[c].name:L"",96);}
 return *next.name&&(*next.exe||*next.path||*next.cls||*next.title)&&mgregex::valid(next.exe)&&mgregex::valid(next.path)&&mgregex::valid(next.cls)&&mgregex::valid(next.title);
}
static void appPending(const W* message){if(!appMatchHelp)return;const W* desired=message?message:appMatchInstruction;W current[1024]{};GetWindowTextW(appMatchHelp,current,1024);if(!eq(current,desired))SetWindowTextW(appMatchHelp,desired);}
static void autoSaveAppDialog(bool finished){
 if(!appDialogLive||!appDialogReady||appDialogSaving||exiting||!configValid)return;
 struct Guard{Guard(){appDialogSaving=true;}~Guard(){appDialogSaving=false;}} guard;
 KillTimer(popup,72);
 Rule next;if(!readAppCandidate(next)){appPending(appText(L"Incomplete edit — not saved.",L"Alteração incompleta — não guardada."));return;}
 auto& records=appDialogExclusion?cfg.e:cfg.a;int count=appDialogExclusion?cfg.ne:cfg.na,index=-1;
 for(int i=0;i<count;++i)if(records[i].id==appDraft.id){index=i;break;}
 if(index<0)return;Rule old=records[index];
 bool blocksChanged=false;
 if(!appDialogExclusion){int n=0;for(int i=0;i<cfg.nb;++i)if(cfg.blocks[i].profile==next.id){++n;if(!draftBlocks(cfg.blocks[i].gesture))blocksChanged=true;}blocksChanged|=n!=appGlobalCount;}
 if(!blocksChanged&&!memcmp(&next,&old,sizeof(Rule))){appPending(nullptr);return;}
 if(appDialogExclusion&&exclusionNeedsWarning(next,&old)){
  bool overlaps=false;for(int i=0;i<cfg.na&&!overlaps;++i)overlaps=possibleRuleOverlap(cfg.a[i],next);
  if(overlaps){
   if(!finished){appPending(appText(L"Finish editing to confirm the exclusion.",L"Termine a edição para confirmar a exclusão."));return;}
   if(!confirmExclusionOverlap(next,&old,popup)){
    const W* values[]={old.name,old.exe,old.path,old.cls,old.title};
    for(int i=0;i<5;++i)SetWindowTextW(appFields[i],values[i]);
    SendMessageW(appEnabled,0xf1,old.enabled,0);SendMessageW(appModeBox,0x14e,old.mode,0);
    appDraft=old;appPending(nullptr);return;
   }
  }
 }
 // Atomic transaction includes inherited-global blocks and category changes.
 Config transaction;if(!transaction.copyFrom(cfg)){appPending(et(MEMORY_FAILURE_E));return;}
 if(appDialogExclusion)transaction.e[index]=next;
 else{
  if(!eq(next.folder,old.folder)){next.uiOrder=0;int c=categoryIndex(transaction,-1,next.folder);if(c>=0)transaction.categories[c].collapsed=0;}
  transaction.a[index]=next;
  if(blocksChanged&&!replaceGlobalBlocks(transaction,next.id,appGlobalDraft.p,appGlobalCount)){appPending(et(MEMORY_FAILURE_E));return;}
 }
 if(!saveconfig(transaction,configpath)){appPending(et(SAVE_FAILURE_E));return;}
 cfg.swap(transaction);appDraft=next;geometryDirty=firstSave=false;publish(cfg);hotkeys();status(tr(STATUS_SAVED));appPending(nullptr);
}
static void closeAppDialog(HWND h){
 if(appDialogLive){autoSaveAppDialog(true);appDialogOK=true;}
 KillTimer(h,72);appDialogDone=true;
}
static void acceptAppDialog(HWND h){
 if(appDialogLive){closeAppDialog(h);return;}
 Rule next;if(!readAppCandidate(next)){
  MessageBoxW(h,appText(L"Enter a name and at least one valid matching field.",L"Introduza um nome e pelo menos um campo de correspondência válido."),L"miniGestures",0x30);return;
 }
 if(!appDialogExclusion&&!replaceGlobalBlocks(cfg,next.id?next.id:cfg.nextid,appGlobalDraft.p,appGlobalCount)){MessageBoxW(h,et(MEMORY_FAILURE_E),L"miniGestures",0x30);return;}
 appDraft=next;appDialogOK=appDialogDone=true;
}
static RECT appFieldFrames[5]{};
static RECT appFieldFrame(HWND edit){return appFieldFrames[GetDlgCtrlID(edit)-110];}
static LR CB appDialogProc(HWND h,UINT m,WP w,LP l){LR uiState;if(nativeFocusState(h,m,w,l,uiState))return uiState;if(m==0x10){closeAppDialog(h);return 0;}if(m==0x113&&w==72){KillTimer(h,72);autoSaveAppDialog(false);return 0;}if(m==0x14)return 1;if(m==0xf){PAINT p{};HDC dc=BeginPaint(h,&p);FillRect(dc,&p.rcPaint,white);for(int i=0;i<5;++i)if(appFields[i]){RECT r=appFieldFrame(appFields[i]);rounded(dc,r,px(5),fieldFill,highContrastTheme&&GetFocus()==appFields[i]?accent:frame);}EndPaint(h,&p);return 0;}if(m==0x2c){auto*d=(MEASUREITEM*)l;if(d->type==3||d->type==2){d->height=px(21);return 1;}}if(m==0x2b){auto*d=(DRAWITEM*)l;if(d->type==4){paintButton(d);return 1;}if(d->type==3||d->type==2){paintRow(d);return 1;}}if(m>=0x133&&m<=0x138){auto brush=controlColor((HDC)w,m,(HWND)l);if(m==0x138&&appMatchHelp&&(HWND)l==appMatchHelp)SetTextColor((HDC)w,muted);return (LR)brush;}if(m==0x111){int id=LO(w),code=HI(w);if(code==7&&(id==119||id==1601))installComboPopup((HWND)l);if(id>=110&&id<=114&&(code==0x100||code==0x200||code==0x300)){InvalidateRect(h,nullptr,0);if(appDialogLive&&appDialogReady&&!appDialogSaving){if(code==0x300){if(!SetTimer(h,72,150,nullptr))autoSaveAppDialog(false);}else if(code==0x200)autoSaveAppDialog(true);}}if(appDialogLive&&appDialogReady&&!appDialogSaving&&((id==119&&(code==8||(code==1&&!SendMessageW((HWND)l,0x157,0,0))))||((id==SELECTOR_ENABLED||id==SELECTOR_INHERIT)&&code==0)))autoSaveAppDialog(true);if(!appDialogExclusion){if(id==1601&&code==1){EnableWindow(appGlobalAdd,SendMessageW(appGlobalCombo,0x147,0,0)>0);return 0;}if(id==1602){int row=(int)SendMessageW(appGlobalCombo,0x147,0,0);if(row>0){int value=(int)SendMessageW(appGlobalCombo,0x150,row,0);if(globalExists(cfg,value)&&!draftBlocks(value)){if(!reserveMore(appGlobalDraft,appGlobalCount)){error();return 0;}appGlobalDraft[appGlobalCount++]=value;refreshAppGlobalControls();autoSaveAppDialog(true);}}return 0;}if(id==1603&&code==1){EnableWindow(appGlobalRemove,SendMessageW(appGlobalList,0x188,0,0)>=0);return 0;}if(id==1604){int row=(int)SendMessageW(appGlobalList,0x188,0,0);if(row>=0){int value=(int)SendMessageW(appGlobalList,0x199,row,0);for(int i=0;i<appGlobalCount;i++)if(appGlobalDraft[i]==value){for(int j=i;j+1<appGlobalCount;j++)appGlobalDraft[j]=appGlobalDraft[j+1];--appGlobalCount;break;}refreshAppGlobalControls();autoSaveAppDialog(true);}return 0;}}if(id==1){acceptAppDialog(h);return 0;}if(id==2){closeAppDialog(h);return 0;}if(id==124){W path[1024]{};if(filechoose(path,false,true,h)){SetWindowTextW(appFields[2],path);if(!SendMessageW(appFields[0],0xe,0,0))SetWindowTextW(appFields[0],basename(path));}return 0;}}return DefWindowProcW(h,m,w,l);}
static HWND selectorCheck(int id,const W* text,int x,int y,int width,bool checked){HWND h=popControl(popup,id,L"BUTTON",text,0x10000|3,x,y,width,22);if(h){flatHover[id]=flatDown[id]=false;flatOld[id]=(PROC)SetWindowLongPtrW(h,-4,(ip)flatProc);SendMessageW(h,0xf1,checked,0);}return h;}
static bool appSelector(Rule& r,bool exclusion){
 if(popup)return false;static bool registered=false;if(!registered){WC c{};c.cbSize=sizeof(c);c.lpfnWndProc=appDialogProc;c.hInstance=inst;c.hCursor=LoadCursorW(nullptr,(const W*)PTR(32512));c.lpszClassName=L"miniGesturesAppSelector";if(!RegisterClassExW(&c))return false;registered=true;}
 appMatchHelp=nullptr;memset(appFields,0,sizeof(appFields));memset(appFieldFrames,0,sizeof(appFieldFrames));appDraft=r;appGlobalDraft.clear();appGlobalCount=0;if(!exclusion){for(int i=0;i<cfg.nb;i++)if(cfg.blocks[i].profile==r.id){if(!reserveMore(appGlobalDraft,appGlobalCount)){error();return false;}appGlobalDraft[appGlobalCount++]=cfg.blocks[i].gesture;}}appDialogExclusion=exclusion;appDialogLive=r.id>0;appDialogReady=appDialogSaving=false;appDrag=-1;appDialogDone=appDialogOK=false;RECT owner{};GetWindowRect(mainwnd,&owner);int width=660,height=exclusion?378:564;popup=CreateWindowExW(1,L"miniGesturesAppSelector",exclusion?(r.id?tr(EXCL):tr(NEW_EXCL)):(r.id?appText(L"Edit application",L"Editar aplicação"):appText(L"New application",L"Nova aplicação")),0x00c80000|0x02000000,owner.left+(owner.right-owner.left-px(width))/2,owner.top+(owner.bottom-owner.top-px(height))/2,px(width),px(height),mainwnd,nullptr,inst,nullptr);if(!popup)return false;themeCaption(popup);themeNative(popup);RECT cr{};GetClientRect(popup,&cr);int w=cr.right*96/dpi,h=cr.bottom*96/dpi;
 auto makeLabel=[&](const W* t,int x,int y,int ww,int hh=20){popControl(popup,0,L"STATIC",t,0x200,x,y,ww,hh);};
 makeLabel(appText(L"Drag a target onto a window, or type matching fields manually.",L"Arraste um alvo para uma janela ou introduza os campos manualmente."),14,12,w-28);
 static const W* matchHelp[]={L"Wildcards * and regex is supported. To trigger, all fields must match.",L"Suporta wildcards * e regex. Todos os campos têm de corresponder.",L"Admite comodines * y regex. Todos los campos deben coincidir.",L"Jokers * et regex pris en charge. Tous les champs doivent correspondre.",L"Wildcards * und Regex unterstützt. Alle Felder müssen übereinstimmen.",L"Supporta wildcard * e regex. Tutti i campi devono corrispondere."};
 appMatchInstruction=matchHelp[cfg.lang];appMatchHelp=popControl(popup,0,L"STATIC",appMatchInstruction,0x200,14,36,w-28,20);
 const W* names[]={tr(NAME),appText(L"Executable",L"Executável"),appText(L"Full file path",L"Caminho completo"),tr(CLASS),tr(TITLE)};const W* values[]={r.name,r.exe,r.path,r.cls,r.title};int limits[]={95,259,259,127,127};int y=66;
 for(int i=0;i<5;i++,y+=33){makeLabel(names[i],14,y,110,25);int reserved=i>=1&&i<=4?(i==2?150:78):0;int outerX=128,outerW=w-142-reserved,outerH=25;appFieldFrames[i]={px(outerX),px(y),px(outerX+outerW),px(y+outerH)};appFields[i]=popControl(popup,110+i,L"EDIT",values[i],0x10000|0x80,outerX+4,y+2,maxn(1,outerW-8),outerH-4);placeNativeEdit(appFields[i],popup,appFieldFrames[i],px(4),px(4),editTextHeight,maxn(1,px(2)));SendMessageW(appFields[i],0xc5,limits[i],0);themeNative(appFields[i]);if(i>=1&&i<=4){HWND b=popControl(popup,124+i,L"BUTTON",appText(L"⊕ Drag",L"⊕ Arrastar"),0x10000|0xb,w-82,y,68,25);appPickOld[i-1]=(PROC)SetWindowLongPtrW(b,-4,(ip)appPickProc);if(i==2)popControl(popup,124,L"BUTTON",tr(BROWSE),0x10000|0xb,w-154,y,68,25);}}
 if(exclusion){makeLabel(tr(MODE),14,y,110,25);appModeBox=popControl(popup,119,L"COMBOBOX",L"",0x10000|0x200000|3|0x10|0x200,128,y,w-142,160);themeNative(appModeBox);installComboPopup(appModeBox);for(int i=0;i<5;i++)SendMessageW(appModeBox,0x143,0,(LP)tr(EXCLUSION_ALL+i));SendMessageW(appModeBox,0x14e,clamp(r.mode,0,4),0);y+=34;appEnabled=selectorCheck(SELECTOR_ENABLED,tr(ENABLED),128,y,w-142,r.enabled);}
 else{makeLabel(appText(L"Category",L"Categoria"),14,y,110,25);appCategoryBox=popControl(popup,119,L"COMBOBOX",L"",0x10000|0x200000|3|0x10|0x200,128,y,w-142,160);themeNative(appCategoryBox);installComboPopup(appCategoryBox);SendMessageW(appCategoryBox,0x143,0,(LP)appText(L"Uncategorized",L"Sem categoria"));int chosen=0;for(int i=0;i<cfg.nc;i++)if(cfg.categories[i].profile==-1){int ix=(int)SendMessageW(appCategoryBox,0x143,0,(LP)cfg.categories[i].name);SendMessageW(appCategoryBox,0x151,ix,i);if(eq(r.folder,cfg.categories[i].name))chosen=ix;}SendMessageW(appCategoryBox,0x14e,chosen,0);y+=34;
 appEnabled=selectorCheck(SELECTOR_ENABLED,tr(ENABLED),128,y,w-142,r.enabled);y+=29;
 appInherit=selectorCheck(SELECTOR_INHERIT,tr(INHERIT),128,y,w-142,r.inherit);y+=29;
 makeLabel(globalBlockText(0),128,y,w-142);y+=24;
 appGlobalCombo=popControl(popup,1601,L"COMBOBOX",L"",0x10000|0x200000|3|0x10|0x200,128,y,w-242,180);themeNative(appGlobalCombo);installComboPopup(appGlobalCombo);
 appGlobalAdd=popControl(popup,1602,L"BUTTON",globalBlockText(1),0x10000|0xb,w-104,y,90,24);y+=30;
 appGlobalList=popControl(popup,1603,L"LISTBOX",L"",0x10000|0x200000|0x800000|1|0x100|0x10|0x40,128,y,w-242,68);themeNative(appGlobalList);
 appGlobalRemove=popControl(popup,1604,L"BUTTON",globalBlockText(2),0x10000|0xb,w-104,y,90,24);refreshAppGlobalControls();}
 if(!appDialogLive)popControl(popup,2,L"BUTTON",et(CANCEL_E),0x10000|0xb,w-210,h-37,94,26);static const W* closeText[]={L"Close",L"Fechar",L"Cerrar",L"Fermer",L"Schließen",L"Chiudi"};popControl(popup,1,L"BUTTON",appDialogLive?closeText[cfg.lang]:et(OK_E),0x10000|0xb,w-110,h-37,96,26);hideNativeFocus(popup);beginDialogOwner();appDialogReady=true;ShowWindow(popup,5);SetFocus(appFields[0]);MSG m{};while(!appDialogDone){int result=GetMessageW(&m,nullptr,0,0);if(result<=0){if(!result)PostQuitMessage((int)m.wParam);break;}if(m.message==0x100&&m.wParam==27){closeAppDialog(popup);break;}if(m.message==0x100&&m.wParam==13){int id=GetDlgCtrlID(m.hwnd);if(id>=110&&id<=114){acceptAppDialog(popup);continue;}}if(!IsDialogMessageW(popup,&m)){TranslateMessage(&m);DispatchMessageW(&m);}}appDialogReady=false;KillTimer(popup,72);DestroyWindow(popup);appGlobalDraft.clear();appGlobalCount=0;appMatchHelp=nullptr;popup=nullptr;endDialogOwner();SetForegroundWindow(mainwnd);if(appDialogOK)r=appDraft;return appDialogOK;
}
static int appIndex(){for(int i=0;i<cfg.na;i++)if(cfg.a[i].id==appId)return i;return -1;}
static bool appCommand(int id,int code){
 if(id==APPSEARCH&&code==0x300){rebuildApps();return true;}
 if(id==APPLIST&&(code==1||code==2)){int d=listdata(APPLIST);if(d>=0&&d<cfg.na){if(appId!=cfg.a[d].id){appId=cfg.a[d].id;appCategory=categoryIndex(cfg,-1,cfg.a[d].folder);choosefirst();txt(SEARCHBOX,L"");refresh();}if(code==2)appCommand(APPEDIT,0);}else if(d<=-2&&-2-d<cfg.nc){appCategory=-2-d;appId=0;if(code==2){cfg.categories[appCategory].collapsed=!cfg.categories[appCategory].collapsed;persist();}choosefirst();refresh();}return true;}
 if(id==APPNEW||id==APPEDIT){int i=appIndex();if(id==APPEDIT&&i<0){if(appCategory>=0&&appCategory<cfg.nc&&showEditor(3,et(NEW_CATEGORY),cfg.categories[appCategory].name)){int other=categoryIndex(cfg,-1,popupText);if(other>=0&&other!=appCategory){error();return true;}for(int a=0;a<cfg.na;a++)if(eq(cfg.a[a].folder,cfg.categories[appCategory].name))cp(cfg.a[a].folder,popupText,96);cp(cfg.categories[appCategory].name,popupText,96);persist();refresh();}return true;}Rule v{};if(id==APPEDIT)v=cfg.a[i];else{if(!reserveMore(cfg.a,cfg.na)||cfg.nextid>=0x7fffffff){error();return true;}v.enabled=v.inherit=1;if(appCategory>=0&&appCategory<cfg.nc&&cfg.categories[appCategory].profile==-1)cp(v.folder,cfg.categories[appCategory].name,96);}if(!(id==APPNEW?createRuleDialog(v,false):appSelector(v,false)))return true;if(id==APPNEW){i=cfg.na++;v.id=cfg.nextid++;txt(APPSEARCH,L"");cfg.a[i]=v;}appId=v.id;appCategory=categoryIndex(cfg,-1,v.folder);bool expanded=appCategory>=0&&cfg.categories[appCategory].collapsed;if(expanded)cfg.categories[appCategory].collapsed=0;if(id==APPNEW||expanded)persist();choosefirst();refresh();return true;}
 if(id==APPCAT){if(createCategoryDialog(APPCAT)){if(categoryIndex(cfg,-1,popupText)>=0){error();return true;}int c=ensureCategory(cfg,-1,popupText);if(c<0){error();return true;}appCategory=c;appId=0;txt(APPSEARCH,L"");choosefirst();persist();refresh();}return true;}
 if(id==APPDEL){int i=appIndex();if(i>=0){if(!confirmDeletion(appText(L"Delete this application and all its gestures?",L"Eliminar esta aplicação e todos os seus gestos?")))return true;int key=cfg.a[i].id;removeGlobalBlocks(cfg,key,0);// Stable compaction: each surviving record moves at most once.
 int keep=0;for(int j=0;j<cfg.ng;j++)if(cfg.g[j].profile!=key){if(keep!=j)cfg.g[keep]=cfg.g[j];++keep;}for(int j=keep;j<cfg.ng;++j)cfg.g[j]=Gesture{};cfg.ng=keep;
 keep=0;for(int j=0;j<cfg.nc;j++)if(cfg.categories[j].profile!=key){if(keep!=j)cfg.categories[keep]=cfg.categories[j];++keep;}cfg.nc=keep;for(int j=i;j<cfg.na-1;j++)cfg.a[j]=cfg.a[j+1];cfg.na--;appId=cfg.na?cfg.a[minn(i,cfg.na-1)].id:0;appCategory=-1;if(appId){int c=categoryIndex(cfg,-1,cfg.a[minn(i,cfg.na-1)].folder);if(c>=0)cfg.categories[c].collapsed=0;}}else if(appCategory>=0&&appCategory<cfg.nc){if(!confirmDeletion(appText(L"Delete this category? Applications will remain.",L"Eliminar esta categoria? As aplicações serão mantidas.")))return true;for(int j=0;j<cfg.na;j++)if(eq(cfg.a[j].folder,cfg.categories[appCategory].name))cfg.a[j].folder[0]=0;for(int j=appCategory;j<cfg.nc-1;j++)cfg.categories[j]=cfg.categories[j+1];cfg.nc--;appCategory=-1;}persist();choosefirst();refresh();return true;}
 return false;
}

static void renameApp(){renameSelected(true);}
static Records<int> copiedGlobalBlocks;static int copiedGlobalCount=0;static Rule copiedApp;static Records<Gesture> copiedAppGestures;static Records<Category> copiedAppCategories;static int copiedAppNG=0,copiedAppNC=0;static bool hasCopiedApp=false;
static void copyApp(int i){if(i<0||i>=cfg.na)return;int gn=0,cn=0;for(int j=0;j<cfg.ng;j++)gn+=cfg.g[j].profile==cfg.a[i].id;for(int j=0;j<cfg.nc;j++)cn+=cfg.categories[j].profile==cfg.a[i].id;if(!copiedAppGestures.reserve(gn)||!copiedAppCategories.reserve(cn)){hasCopiedApp=false;error();return;}copiedGlobalCount=0;for(int j=0;j<cfg.nb;j++)if(cfg.blocks[j].profile==cfg.a[i].id){if(!reserveMore(copiedGlobalBlocks,copiedGlobalCount)){hasCopiedApp=false;error();return;}copiedGlobalBlocks[copiedGlobalCount++]=cfg.blocks[j].gesture;}copiedApp=cfg.a[i];copiedAppNG=copiedAppNC=0;for(int j=0;j<cfg.ng;j++)if(cfg.g[j].profile==copiedApp.id)copiedAppGestures[copiedAppNG++]=cfg.g[j];for(int j=0;j<cfg.nc;j++)if(cfg.categories[j].profile==copiedApp.id)copiedAppCategories[copiedAppNC++]=cfg.categories[j];hasCopiedApp=true;}
static void pasteApp(int parent){if(!hasCopiedApp)return;if(!reserveMore(cfg.blocks,cfg.nb,copiedGlobalCount)){error();return;}int i=cloneApp(cfg,copiedApp,copiedAppGestures,copiedAppNG,copiedAppCategories,copiedAppNC,parent);if(i<0){error();return;}appId=cfg.a[i].id;replaceGlobalBlocks(cfg,appId,copiedGlobalBlocks.p,copiedGlobalCount);appCategory=parent;txt(APPSEARCH,L"");txt(SEARCHBOX,L"");choosefirst();persist();refresh();SetFocus(ctrl(APPLIST));}
// Toggle only the saved profile's enabled flag; preserve all its gestures
// and inheritance settings. Resolve its stable ID after the menu closes.
static void toggleApplicationEnabled(int profileId){
 if(exiting||!configValid)return;
 for(int i=0;i<cfg.na;++i)if(cfg.a[i].id==profileId){
  int previous=cfg.a[i].enabled;cfg.a[i].enabled=!previous;
  if(!persist())cfg.a[i].enabled=previous;
  rebuildApps();return;
 }
}
static void contextApps(HWND h,LP l){POINT p{(short)LO(l),(short)HI(l)};int row=-1;if(p.x==-1&&p.y==-1){row=ls(APPLIST);RECT r{};if(row>=0)SendMessageW(h,0x198,row,(LP)&r);p={r.left+px(8),r.bottom};ClientToScreen(h,&p);}else{POINT q=p;ScreenToClient(h,&q);row=rowAt(h,(LP)((u16)q.x|((u32)(u16)q.y<<16)));}int d=rowData(h,row),c=catFromData(d);int toggleId=d>=0&&d<cfg.na?cfg.a[d].id:0;if(row>=0){sl(APPLIST,row);appCommand(APPLIST,1);}else sl(APPLIST,-1);HMENU menu=CreatePopupMenu();AppendMenuW(menu,0,3101,appText(L"Add app",L"Adicionar aplicação"));AppendMenuW(menu,d>=0?0:1,3102,appText(L"Edit application",L"Editar aplicação"));if(toggleId){static const W* enableText[]={L"Enable application",L"Ativar aplicação",L"Activar aplicación",L"Activer l’application",L"Anwendung aktivieren",L"Attiva applicazione"};static const W* disableText[]={L"Disable application",L"Desativar aplicação",L"Desactivar aplicación",L"Désactiver l’application",L"Anwendung deaktivieren",L"Disattiva applicazione"};AppendMenuW(menu,0,3113,cfg.a[d].enabled?disableText[cfg.lang]:enableText[cfg.lang]);}AppendMenuW(menu,d>=0?0:1,3103,appText(L"Delete application",L"Eliminar aplicação"));AppendMenuW(menu,d>=0?0:1,3104,appText(L"Duplicate application",L"Duplicar aplicação"));AppendMenuW(menu,d>=0?0:1,3105,appText(L"Rename application",L"Mudar nome da aplicação"));AppendMenuW(menu,0x800,0,nullptr);AppendMenuW(menu,d>=0?0:1,3106,appText(L"Copy application",L"Copiar aplicação"));AppendMenuW(menu,hasCopiedApp?0:1,3107,appText(L"Paste application",L"Colar aplicação"));if(d>=0&&*cfg.a[d].folder)AppendMenuW(menu,0,3108,et(MOVE_OUTSIDE));AppendMenuW(menu,0x800,0,nullptr);AppendMenuW(menu,0,3109,et(NEW_CATEGORY));AppendMenuW(menu,c>=0?0:1,3110,et(DELETE_CATEGORY));AppendMenuW(menu,c>=0?0:1,3111,et(RENAME_CATEGORY));if(c>=0)AppendMenuW(menu,0,3112,cfg.categories[c].collapsed?appText(L"Expand category",L"Expandir categoria"):appText(L"Collapse category",L"Recolher categoria"));UINT a=TrackPopupMenu(menu,0x100|2,p.x,p.y,0,mainwnd,nullptr);DestroyMenu(menu);
 if(a==3101){if(row<0){appCategory=-1;}appCommand(APPNEW,0);}else if(a==3102)appCommand(APPEDIT,0);else if(a==3113&&toggleId)toggleApplicationEnabled(toggleId);else if(a==3103||a==3110)appCommand(APPDEL,0);else if(a==3104){copyApp(d);pasteApp(appParent(cfg,d));}else if(a==3105||a==3111)renameApp();else if(a==3106)copyApp(d);else if(a==3107)pasteApp(c>=0?c:d>=0?appParent(cfg,d):-1);else if(a==3108){moveAppNode(cfg,d,-1,-1,false,false);appCategory=-1;persist();rebuildApps();}else if(a==3109)appCommand(APPCAT,0);else if(a==3112){cfg.categories[c].collapsed=!cfg.categories[c].collapsed;persist();rebuildApps();}}
