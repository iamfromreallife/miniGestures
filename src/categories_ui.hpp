static void command(int,int);
static int catFromData(int d){return d<=-2?-2-d:-1;}
static int rowData(HWND h,int row){return row<0?-1:(int)SendMessageW(h,0x199,row,0);}
static int rowData(int row){return rowData(ctrl(LIST),row);}
static int rowAt(HWND h,LP l){int n=(int)SendMessageW(h,0x18b,0,0),top=(int)SendMessageW(h,0x18e,0,0);RECT r{},bounds{};int y=(short)HI(l),x=(short)LO(l);if(top<0||top>=n||!GetClientRect(h,&bounds)||x<0||x>=bounds.right||y<0||y>=bounds.bottom||SendMessageW(h,0x198,top,(LP)&r)<0||r.bottom<=r.top||y<r.top)return -1;int delta=(y-r.top)/(r.bottom-r.top);if(delta>=n-top)return -1;int i=top+delta;if(SendMessageW(h,0x198,i,(LP)&r)<0)return -1;return y>=r.top&&y<r.bottom?i:-1;}
static void toggleCategory(int c){if(c<0||c>=cfg.nc)return;cfg.categories[c].collapsed=!cfg.categories[c].collapsed;categorySelection=c;persist();rebuildlist();relayout();}
// Inline editor overlays the selected row, keeping list selection and keyboard focus native.
static HWND inlineRename=nullptr;static PROC inlineOld=nullptr;static int renameData=-1,renamePage=0,renameProfile=0;static bool renameGesture=false,renameApplication=false;
static void finishInlineRename(bool commit,bool focusList){
 if(!inlineRename)return;HWND h=inlineRename;inlineRename=nullptr;W name[96]{};GetWindowTextW(h,name,96);int n=len(name),start=0;while(start<n&&(name[start]==L' '||name[start]==L'\t'))start++;while(n>start&&(name[n-1]==L' '||name[n-1]==L'\t'))n--;name[n]=0;if(start)for(int i=0;i<=n-start;i++)name[i]=name[i+start];
 SetWindowLongPtrW(h,-4,(ip)inlineOld);DestroyWindow(h);if(focusList)SetFocus(ctrl(renameApplication?APPLIST:LIST));if(!commit||!*name||settings||page!=renamePage||(renameGesture&&currentProfile()!=renameProfile)){InvalidateRect(ctrl(renameApplication?APPLIST:LIST),nullptr,0);return;}
 int d=renameData,c=(renameGesture||renameApplication||renamePage==2)?catFromData(d):-1;if(c>=0&&c<cfg.nc){auto&v=cfg.categories[c];int existing=categoryIndex(cfg,v.profile,name);if(existing>=0&&existing!=c){error();return;}if(eq(v.name,name))return;if(renamePage==2){if(!renameExclusionCategory(cfg,c,name)){error();return;}categorySelection=c;ruleIndex=-1;persist();rebuildlist();relayout();return;}if(renameApplication){for(int i=0;i<cfg.na;i++)if(eq(cfg.a[i].folder,v.name))cp(cfg.a[i].folder,name,96);cp(v.name,name,96);appCategory=c;persist();rebuildApps();return;}for(int i=0;i<cfg.ng;i++)if(cfg.g[i].profile==v.profile&&eq(cfg.g[i].folder,v.name))cp(cfg.g[i].folder,name,96);if(edit.profile==v.profile&&eq(edit.folder,v.name))cp(edit.folder,name,96);cp(v.name,name,96);categorySelection=c;}
 else if(d>=0){if(renameApplication){if(d>=cfg.na)return;cp(cfg.a[d].name,name,96);persist();rebuildApps();return;}if(renameGesture){if(d>=cfg.ng||cfg.g[d].profile!=renameProfile)return;cp(cfg.g[d].name,name,96);if(selected==d){cp(edit.name,name,96);txt(NAMEBOX,name);}}else{int count=page==1?cfg.na:cfg.ne;if(d>=count)return;cp((page==1?cfg.a[d]:cfg.e[d]).name,name,96);if(ruleIndex==d){cp(rule.name,name,96);txt(NAMEBOX,name);}}}else return;
 persist();rebuildlist();relayout();
}
static LR CB inlineProc(HWND h,UINT m,WP w,LP l){PROC original=inlineOld;if(m==0x100&&(w==13||w==0x1b)){finishInlineRename(w==13,true);return 0;}if(m==0x87)return CallWindowProcW(original,h,m,w,l)|4;if(m==8){LR r=CallWindowProcW(original,h,m,w,l);if(inlineRename==h)finishInlineRename(true,false);return r;}return CallWindowProcW(original,h,m,w,l);}
static void renameSelected(bool apps=false){if(settings||inlineRename)return;int id=apps?APPLIST:LIST;int row=ls(id),d=listdata(id),c=(apps||gstview()||page==2)?catFromData(d):-1;const W*name=nullptr;if(c>=0&&c<cfg.nc)name=cfg.categories[c].name;else if(d>=0)name=apps?cfg.a[d].name:gstview()?cfg.g[d].name:(page==1?cfg.a[d].name:cfg.e[d].name);if(!name){if(apps)return;if((gstview()?selected:ruleIndex)<0){SetFocus(ctrl(NAMEBOX));SendMessageW(ctrl(NAMEBOX),0xb1,0,-1);}return;}
 HWND list=ctrl(id);RECT r{},bounds{};if(SendMessageW(list,0x198,row,(LP)&r)<0)return;GetClientRect(list,&bounds);if(r.top<0||r.bottom>bounds.bottom){SendMessageW(list,0x197,row,0);if(SendMessageW(list,0x198,row,(LP)&r)<0)return;}int left=px(c>=0?36:apps?(*cfg.a[d].folder?32:19):page==2?(*cfg.e[d].folder?23:7):gstview()&&*cfg.g[d].folder?32:19);auto band=mgtext::editBand(r.bottom-r.top,editTextHeight,maxn(1,px(2)));int top=r.top+band.top;renameData=d;renamePage=page;renameProfile=currentProfile();renameApplication=apps;renameGesture=!apps&&gstview();inlineRename=CreateWindowExW(0,L"EDIT",name,0x50810080,left,top,maxn(px(20),r.right-left-px(3)),band.height,list,PTR(145),inst,nullptr);if(!inlineRename)return;themeNative(inlineRename);SendMessageW(inlineRename,0x30,(WP)font,1);alignNativeEdit(inlineRename,list,r,editTextHeight,maxn(1,px(2)));SendMessageW(inlineRename,0xc5,95,0);inlineOld=(PROC)SetWindowLongPtrW(inlineRename,-4,(ip)inlineProc);SetFocus(inlineRename);SendMessageW(inlineRename,0xb1,0,-1);}
static void newCategory(){if(!gstview()&&(settings||page!=2))return;int scope=page==2?-2:currentProfile();if(!createCategoryDialog(CATBTN))return;if(categoryIndex(cfg,scope,popupText)>=0){error();return;}int c=ensureCategory(cfg,scope,popupText);if(c<0){error();return;}gestureDraft=false;categorySelection=c;if(page==2){ruleIndex=-1;txt(SEARCHBOX,L"");}persist();rebuildlist();relayout();}
static void deleteCategory(int c){if(c<0||c>=cfg.nc)return;if(page==2){if(!confirmDeletion(cfg.lang==1?L"Eliminar a categoria? As exclusões serão mantidas.":L"Delete this category? Exclusions will be kept."))return;if(!removeExclusionCategory(cfg,c))return;categorySelection=-1;choosefirst();persist();refresh();return;}if(!confirmDeletion(et(DELETE_CAT_HELP)))return;auto&v=cfg.categories[c];for(int i=0;i<cfg.ng;i++)if(cfg.g[i].profile==v.profile&&eq(cfg.g[i].folder,v.name))cfg.g[i].folder[0]=0;if(edit.profile==v.profile&&eq(edit.folder,v.name))edit.folder[0]=0;for(int i=c;i<cfg.nc-1;i++)cfg.categories[i]=cfg.categories[i+1];cfg.nc--;categorySelection=-1;persist();rebuildlist();relayout();}
// Internal clipboard stores the saved gesture by value, not a list index.
static Gesture copiedGesture;static bool hasCopiedGesture=false;
static void pasteIntoCategory(int c){
 if(!gstview()||!hasCopiedGesture)return;
 int oldCount=cfg.ng,oldNext=cfg.nextid,oldCollapsed=c>=0?cfg.categories[c].collapsed:0;bool disabled=false;
 int i=pasteGesture(cfg,copiedGesture,currentProfile(),c,disabled);if(i<0){MessageBoxW(mainwnd,et(MEMORY_FAILURE_E),L"miniGestures",0x30);return;}
 if(c>=0)cfg.categories[c].collapsed=0;
 if(!persist()){cfg.ng=oldCount;cfg.nextid=oldNext;if(c>=0)cfg.categories[c].collapsed=oldCollapsed;return;}
 gestureDraft=false;categorySelection=-1;selected=i;edit=cfg.g[i];txt(SEARCHBOX,L"");refresh();SetFocus(ctrl(LIST));
 if(disabled)MessageBoxW(mainwnd,et(PASTE_CONFLICT_E),L"miniGestures",0x40);
}
static void contextApps(HWND h,LP l);
static void renameApp();
static Rule copiedExclusion;static bool hasCopiedExclusion=false;
static void pasteExclusion(int parent){if(!hasCopiedExclusion)return;int i=cloneExclusion(cfg,copiedExclusion,parent);if(i<0){error();return;}ruleIndex=i;rule=cfg.e[i];categorySelection=-1;txt(SEARCHBOX,L"");persist();refresh();SetFocus(ctrl(LIST));}
static void contextList(HWND h,LP l){POINT p{(short)LO(l),(short)HI(l)};int row=-1;if(p.x==-1&&p.y==-1){row=ls(LIST);RECT r{};if(row>=0)SendMessageW(h,0x198,row,(LP)&r);p={r.left+px(8),r.bottom};ClientToScreen(h,&p);}else{POINT q=p;ScreenToClient(h,&q);row=rowAt(h,(LP)((u16)q.x|((u32)(u16)q.y<<16)));}int d=rowData(row);if(row>=0){sl(LIST,row);command(LIST,1);}else{sl(LIST,-1);if(!settings&&page==2)command(LIST,1);}HMENU menu=CreatePopupMenu();bool g=gstview(),ex=!settings&&page==2;int c=(g||ex)?catFromData(d):-1;AppendMenuW(menu,0,3001,g?et(NEW_GESTURE_E):tr(NEW_EXCL));AppendMenuW(menu,d>=0?0:1,3002,g?et(DELETE_GESTURE_E):tr(REMOVE));AppendMenuW(menu,d>=0?0:1,3003,g?et(DUP_GESTURE_E):tr(DUP));AppendMenuW(menu,d>=0?0:1,3004,g?et(RENAME_GESTURE_E):et(RENAME_E));if(g){AppendMenuW(menu,0x800,0,nullptr);AppendMenuW(menu,d>=0?0:1,3009,et(COPY_GESTURE_E));AppendMenuW(menu,hasCopiedGesture&&(c>=0||row<0)?0:1,3010,et(PASTE_GESTURE_E));if(d>=0&&*cfg.g[d].folder)AppendMenuW(menu,0,3008,et(MOVE_OUTSIDE));AppendMenuW(menu,0x800,0,nullptr);AppendMenuW(menu,0,3005,et(NEW_CATEGORY));AppendMenuW(menu,c>=0?0:1,3006,et(DELETE_CATEGORY));AppendMenuW(menu,c>=0?0:1,3007,et(RENAME_CATEGORY));}if(ex){AppendMenuW(menu,d>=0?0:1,3011,cfg.lang==1?L"Editar exclusão":L"Edit exclusion");AppendMenuW(menu,0x800,0,nullptr);AppendMenuW(menu,d>=0?0:1,3009,cfg.lang==1?L"Copiar exclusão":L"Copy exclusion");AppendMenuW(menu,hasCopiedExclusion?0:1,3010,cfg.lang==1?L"Colar exclusão":L"Paste exclusion");if(d>=0&&*cfg.e[d].folder)AppendMenuW(menu,0,3008,et(MOVE_OUTSIDE));AppendMenuW(menu,0x800,0,nullptr);AppendMenuW(menu,0,3005,et(NEW_CATEGORY));AppendMenuW(menu,c>=0?0:1,3006,et(DELETE_CATEGORY));AppendMenuW(menu,c>=0?0:1,3007,et(RENAME_CATEGORY));if(c>=0)AppendMenuW(menu,0,3012,cfg.categories[c].collapsed?L"Expand category":L"Collapse category");}UINT a=TrackPopupMenu(menu,0x100|2,p.x,p.y,0,mainwnd,nullptr);DestroyMenu(menu);if(a==3001){newAtRoot=row<0;command(NEWBTN,0);}if(a==3002&&d>=0)command(DELBTN,0);if(a==3003&&d>=0){if(ex){copiedExclusion=cfg.e[d];hasCopiedExclusion=true;pasteExclusion(ruleParent(cfg,d,true));}else command(DUPBTN,0);}if(a==3004||a==3007)renameSelected();if(a==3009&&g&&d>=0&&d<cfg.ng){copiedGesture=cfg.g[d];hasCopiedGesture=true;}if(a==3010&&g&&(c>=0||row<0))pasteIntoCategory(c);if(a==3005)newCategory();if(a==3006)deleteCategory(c);if(ex){if(a==3011&&d>=0)command(LIST,2);if(a==3012&&c>=0)toggleCategory(c);if(a==3009&&d>=0){copiedExclusion=cfg.e[d];hasCopiedExclusion=true;}if(a==3010)pasteExclusion(c>=0?c:d>=0?ruleParent(cfg,d,true):-1);if(a==3008&&d>=0){moveRuleNode(cfg,d,-1,-1,false,false,true);rule=cfg.e[d];persist();rebuildlist();}return;}if(a==3008&&d>=0){cfg.g[d].folder[0]=0;if(selected==d)edit.folder[0]=0;persist();rebuildlist();}}
// The native LISTBOX button-down handler runs a private tracking loop. Own
// the entire left-button gesture instead, while preserving the native list,
// keyboard navigation, context menus and scrollbar behavior.
static PROC listOld,appListOld;static HWND dragOwner=nullptr;static int dragSource=-1;static POINT dragStart{};static bool dragging=false;
struct DropTarget{int row=-1,gesture=-1,category=-1;bool inside=false,before=false,valid=false;RECT marker{};bool outline=false;};
static DropTarget dropTarget;
// miniWindowManager's eased floating-row preview, adapted to the native
// owner-drawn LISTBOX and its existing category-aware drop semantics.
static struct ListDragAnimation{
 Records<double> positions;
 int count=0,first=-1,span=1,height=0,offset=0,slot=0;
 double floating=0;
 POINT pointer{};
 DWORD frame=0,scroll=0,released=0;
 bool settling=false,committing=false;
 ButtonBuffer buffer;
} listAnimation;
static int roundedPosition(double v){return (int)(v>=0?v+0.5:v-0.5);}
static int dragSlot(int row,int first,int span,int insertion){
 if(row>=first&&row<first+span)return insertion+row-first;
 int reduced=row>=first+span?row-span:row;
 return reduced>=insertion?reduced+span:reduced;
}
static int rowCount(HWND h){return (int)SendMessageW(h,0x18b,0,0);}
static bool rowRect(HWND h,int i,RECT&r){return i>=0&&SendMessageW(h,0x198,i,(LP)&r)>=0;}
static int findCategoryRow(HWND h,int c){for(int i=0;i<rowCount(h);i++)if(rowData(h,i)==-2-c)return i;return -1;}
static DropTarget hitDrop(HWND h,int x,int y){
 DropTarget t;RECT b{};GetClientRect(h,&b);if(x<0||x>=b.right||y<0||y>=b.bottom)return t;
 t.valid=true;t.row=rowAt(h,(LP)((u16)x|((u32)(u16)y<<16)));int d=rowData(h,t.row);bool apps=h==ctrl(APPLIST),ex=!apps&&page==2;RECT r{};
 if(t.row<0){int last=rowCount(h)-1;if(!rowRect(h,last,r))r={0,0,b.right,0};int yy=clamp(r.bottom,0,maxn(0,b.bottom-px(3)));t.marker={px(2),yy,b.right-px(2),yy+px(3)};return t;}
 if(!rowRect(h,t.row,r)){t.valid=false;return t;}
 t.before=y<(r.top+r.bottom)/2;
 if(d>=0&&d<(apps?cfg.na:ex?cfg.ne:cfg.ng)){t.gesture=d;t.category=apps?appParent(cfg,d):ex?ruleParent(cfg,d,true):categoryIndex(cfg,cfg.g[d].profile,cfg.g[d].folder);t.inside=t.category>=0&&x>=px(18)&&dragSource>=0;}
 else if(d<=-2){t.category=catFromData(d);if(t.category<0||t.category>=cfg.nc){t.valid=false;return t;}t.inside=x>=px(18)&&dragSource>=0;if(t.inside){t.outline=true;t.marker={r.left+px(1),r.top+px(1),r.right-px(1),r.bottom-px(1)};return t;}}
 // Dropping in the left gutter of a category or its children means top-level.
 // Move the insertion line to the actual edge of the entire category block.
 if(t.category>=0&&!t.inside){int head=findCategoryRow(h,t.category);if(head>=0){int edge=head;if(!t.before)while(edge+1<rowCount(h)){int g=rowData(h,edge+1);if(g<0||(apps?appParent(cfg,g):ex?ruleParent(cfg,g,true):categoryIndex(cfg,cfg.g[g].profile,cfg.g[g].folder))!=t.category)break;edge++;}RECT q{};if(rowRect(h,edge,q))r=q;}}
 int yy=clamp((t.before?r.top:r.bottom)-px(1),0,maxn(0,b.bottom-px(3)));t.marker={px(t.inside?22:2),yy,b.right-px(2),yy+px(3)};return t;
}
static int dragRowParent(HWND h,int d){
 if(d<0)return -1;
 if(h==ctrl(APPLIST))return d<cfg.na?appParent(cfg,d):-1;
 if(page==2)return d<cfg.ne?ruleParent(cfg,d,true):-1;
 return d<cfg.ng?categoryIndex(cfg,cfg.g[d].profile,cfg.g[d].folder):-1;
}
static int categoryEndRow(HWND h,int header,int category){
 int end=header+1;while(end<rowCount(h)&&dragRowParent(h,rowData(h,end))==category)++end;return end;
}
static int insertionRow(HWND h,const DropTarget&t){
 auto&a=listAnimation;if(!t.valid)return a.first;
 int edge=t.row<0?a.count:t.row+(t.before?0:1);
 if(t.category>=0){
  int header=findCategoryRow(h,t.category);
  if(header>=0){
   if(!t.inside)edge=t.before?header:categoryEndRow(h,header,t.category);
   else if(t.gesture<0)edge=categoryEndRow(h,header,t.category);
  }
 }
 if(edge>a.first)edge-=minn(a.span,edge-a.first);
 return clamp(edge,0,maxn(0,a.count-a.span));
}
static bool beginListAnimation(HWND h){
 auto&a=listAnimation;int n=rowCount(h),row=-1;
 for(int i=0;i<n;++i)if(rowData(h,i)==dragSource){row=i;break;}
 RECT r{},area{};if(row<0||!rowRect(h,row,r)||!GetClientRect(h,&area)||r.bottom<=r.top||!a.positions.reserve(n))return false;
 HDC dc=GetDC(h);bool ready=dc&&a.buffer.ensure(dc,maxn(1,area.right),maxn(1,area.bottom));if(dc)ReleaseDC(h,dc);if(!ready)return false;
 a.count=n;a.first=row;a.span=dragSource<=-2?categoryEndRow(h,row,catFromData(dragSource))-row:1;
 a.height=r.bottom-r.top;a.offset=clamp(dragStart.y-r.top,0,a.height-1);
 a.slot=row;a.floating=r.top;a.pointer=dragStart;a.frame=a.scroll=GetTickCount();a.released=0;a.settling=a.committing=false;
 for(int i=0;i<n;++i)a.positions[i]=(double)i;
 if(!SetTimer(h,71,16,nullptr))return false;
 listPreviewOwner=h;InvalidateRect(h,nullptr,0);return true;
}
static void updateDrop(HWND h,int x,int y){
 auto&a=listAnimation;RECT area{};GetClientRect(h,&area);a.pointer={x,y};
 dropTarget=hitDrop(h,x,y);a.slot=insertionRow(h,dropTarget);
 a.floating=clamp(y-a.offset,0,maxn(0,area.bottom-a.span*a.height));
 InvalidateRect(h,nullptr,0);
}
static void cancelListDrag(HWND h,bool releaseMouse=true){
 bool had=dragSource!=-1;bool preview=listPreviewOwner==h;
 if(had&&dragOwner!=h)return;
 dragSource=-1;dragOwner=nullptr;dragging=false;listPreviewOwner=nullptr;
 auto&a=listAnimation;a.first=-1;a.count=0;a.settling=a.committing=false;
 KillTimer(h,71);dropTarget=DropTarget{};
 if(had&&releaseMouse)ReleaseCapture();
 if(preview)InvalidateRect(h,nullptr,0);
}
static bool paintListAnimation(HWND h,HDC dc){
 auto&a=listAnimation;RECT area{};if(!GetClientRect(h,&area)||area.right<1||area.bottom<1)return true;
 if(a.committing)return true; // Keep final composited pixels until native rows are replaced.
 int top=(int)SendMessageW(h,0x18e,0,0);RECT first{};
 if(a.count!=rowCount(h)||top<0||!rowRect(h,top,first)||first.bottom-first.top!=a.height)return false;
 if(!a.buffer.ensure(dc,area.right,area.bottom))return false;
 H old=SelectObject(a.buffer.dc,a.buffer.bmp);if(!old||old==PTR(-1))return false;
 HDC mem=a.buffer.dc;FillRect(mem,&area,fieldBrush);int origin=first.top-top*a.height;
 auto paint=[&](int i,int y,bool floating){
  if(y>=area.bottom||y+a.height<=0)return;
  DRAWITEM d{};d.type=2;d.id=h==ctrl(APPLIST)?APPLIST:LIST;d.item=i;d.state=(floating&&i==a.first)?1:0;d.hwnd=h;d.dc=mem;d.rect={0,y,area.right,y+a.height};d.data=(up)rowData(h,i);
  paintRowCore(&d);
 };
 for(int i=0;i<a.count;++i)if(i<a.first||i>=a.first+a.span)paint(i,origin+roundedPosition(a.positions[i]*a.height),false);
 if(dropTarget.valid&&dropTarget.outline&&dropTarget.row>=0&&(dropTarget.row<a.first||dropTarget.row>=a.first+a.span)){
  int y=origin+roundedPosition(a.positions[dropTarget.row]*a.height),z=maxn(1,px(2));
  if(y>=0&&y+a.height<=area.bottom){fillSolid(mem,{0,y,area.right,y+z},accent);fillSolid(mem,{0,y+a.height-z,area.right,y+a.height},accent);fillSolid(mem,{0,y,z,y+a.height},accent);fillSolid(mem,{area.right-z,y,area.right,y+a.height},accent);}
 }
 for(int j=0;j<a.span;++j)paint(a.first+j,roundedPosition(a.floating)+j*a.height,true);
 BitBlt(dc,0,0,area.right,area.bottom,mem,0,0,0xcc0020);SelectObject(mem,old);return true;
}
// The last frame uses the newly committed native rows, also composited.
// This avoids a native clear between the animation and the settled order.
static HWND finalListFrame=nullptr;
static bool paintFinalListFrame(HWND h,HDC dc){
 RECT area{};if(!GetClientRect(h,&area)||area.right<1||area.bottom<1)return true;
 auto& buffer=listAnimation.buffer;
 if(!buffer.ensure(dc,area.right,area.bottom))return false;
 H old=SelectObject(buffer.dc,buffer.bmp);if(!old||old==PTR(-1))return false;
 FillRect(buffer.dc,&area,fieldBrush);
 int top=(int)SendMessageW(h,0x18e,0,0),n=rowCount(h),selectedRow=(int)SendMessageW(h,0x188,0,0);
 for(int i=maxn(0,top);i<n;++i){
  RECT row{};if(!rowRect(h,i,row)||row.top>=area.bottom)break;
  if(row.bottom<=0)continue;
  DRAWITEM d{};d.type=2;d.id=h==ctrl(APPLIST)?APPLIST:LIST;d.item=i;d.state=i==selectedRow?1:0;d.hwnd=h;d.dc=buffer.dc;d.rect=row;d.data=(up)rowData(h,i);paintRowCore(&d);
 }
 BitBlt(dc,0,0,area.right,area.bottom,buffer.dc,0,0,0xcc0020);SelectObject(buffer.dc,old);return true;
}
static void finishDrop(int,const DropTarget&);
static void finishAppDrop(int,const DropTarget&);
static void finishExclusionDrop(int,const DropTarget&);
static void commitListAnimation(HWND h){
 auto&a=listAnimation;int source=dragSource;DropTarget t=dropTarget;bool apps=h==ctrl(APPLIST),ex=!apps&&page==2;
 a.committing=true;KillTimer(h,71);
 // Native list reset/selection changes during persistence must not expose
 // the old row arrangement. paintRow suppresses native owner-draw until
 // the final list has been rebuilt with redraw disabled.
 if(apps)finishAppDrop(source,t);else if(ex)finishExclusionDrop(source,t);else finishDrop(source,t);
 cancelListDrag(h,false);
 if(IsWindowVisible(h)){
  finalListFrame=h;InvalidateRect(h,nullptr,0);UpdateWindow(h);finalListFrame=nullptr;
 }
}
static void finishPendingListDrop(){
 if(!dragOwner||listAnimation.committing)return;
 HWND h=dragOwner;
 if(listAnimation.settling&&dragging)commitListAnimation(h);
 else cancelListDrag(h);
}
static void animateListDrag(HWND h){
 auto&a=listAnimation;if(!dragging||listPreviewOwner!=h||a.committing)return;
 if(a.count!=rowCount(h)){cancelListDrag(h);return;}
 DWORD now=GetTickCount();RECT area{};GetClientRect(h,&area);
 if(!a.settling&&now-a.scroll>=75){
  POINT p{};GetCursorPos(&p);ScreenToClient(h,&p);
  int top=(int)SendMessageW(h,0x18e,0,0),next=top;RECT last{};
  if(p.x>=0&&p.x<area.right){
   if(p.y<px(16)&&p.y>=-px(24)&&top>0)--next;
   else if(p.y>area.bottom-px(16)&&p.y<=area.bottom+px(24)&&rowRect(h,a.count-1,last)&&last.bottom>area.bottom)++next;
   if(next!=top){
    SendMessageW(h,0x0b,0,0);SendMessageW(h,0x197,next,0);
    updateDrop(h,p.x,clamp(p.y,0,maxn(0,area.bottom-1)));SendMessageW(h,0x0b,1,0);
   }
  }
  a.scroll=now;
 }
 double ease=(double)(now-a.frame)/55.0;if(ease>0.65)ease=0.65;a.frame=now;
 bool moving=false,changed=false;
 for(int i=0;i<a.count;++i){
  if(i>=a.first&&i<a.first+a.span)continue;
  double target=dragSlot(i,a.first,a.span,a.slot),&pos=a.positions[i];
  int prior=roundedPosition(pos*a.height);pos+=(target-pos)*ease;
  double error=(target-pos)*a.height;if(error>0.5||error< -0.5)moving=true;else pos=target;
  changed|=prior!=roundedPosition(pos*a.height);
 }
 if(a.settling){
  int top=(int)SendMessageW(h,0x18e,0,0);RECT first{};if(!rowRect(h,top,first)){cancelListDrag(h,false);return;}
  double target=first.top+(a.slot-top)*a.height;a.floating+=(target-a.floating)*ease;
  double error=target-a.floating;
  if((!moving&&error<=0.5&&error>=-0.5)||now-a.released>=250){commitListAnimation(h);return;}
 }
 if(moving||changed||a.settling)InvalidateRect(h,nullptr,0);
}
static int reorderCategoryBlock(Config& c,int sourceCat,const DropTarget&t){if(sourceCat<0||sourceCat>=c.nc)return -1;int profile=c.categories[sourceCat].profile;struct Block{int type,idx;};Records<Block> blocks;Records<bool> seen;int total;if(!addCount(c.ng,c.nc,total)||!blocks.reserve(total)||!seen.reserve(c.nc))return -1;int nb=0;for(int i=0;i<c.ng;i++)if(c.g[i].profile==profile){int cat=categoryIndex(c,profile,c.g[i].folder);if(cat>=0){if(!seen[cat]){seen[cat]=1;blocks[nb++]={1,cat};}}else blocks[nb++]={0,i};}for(int i=0;i<c.nc;i++)if(c.categories[i].profile==profile&&!seen[i])blocks[nb++]={1,i};int sourceBlock=-1;for(int i=0;i<nb;i++)if(blocks[i].type==1&&blocks[i].idx==sourceCat){sourceBlock=i;break;}if(sourceBlock<0)return -1;int targetBlock=nb;int targetCat=t.category; if(t.gesture>=0){int cat=categoryIndex(c,profile,c.g[t.gesture].folder);targetBlock=-1;if(cat>=0)for(int i=0;i<nb;i++)if(blocks[i].type==1&&blocks[i].idx==cat){targetBlock=i;break;}if(cat<0)for(int i=0;i<nb;i++)if(blocks[i].type==0&&blocks[i].idx==t.gesture){targetBlock=i;break;}}else if(targetCat>=0){for(int i=0;i<nb;i++)if(blocks[i].type==1&&blocks[i].idx==targetCat){targetBlock=i;break;}}if(targetBlock<0)targetBlock=nb-1;if(targetBlock==sourceBlock)return sourceCat;Block source=blocks[sourceBlock];for(int i=sourceBlock;i<nb-1;i++)blocks[i]=blocks[i+1];nb--;int insert=targetBlock;if(targetBlock>sourceBlock)insert--;if(insert<0)insert=0;if(insert>nb)insert=nb;if((t.gesture>=0||targetCat>=0)&&!t.before)insert++;insert=clamp(insert,0,nb);for(int i=nb;i>insert;i--)blocks[i]=blocks[i-1];blocks[insert]=source;nb++;auto* oldG=(Gesture*)alloc(sizeof(Gesture)*maxn(1,c.ng));auto* oldC=(Category*)alloc(sizeof(Category)*maxn(1,c.nc));if(!oldG||!oldC){freep(oldG);freep(oldC);return -1;}if(c.ng)memcpy(oldG,c.g.p,sizeof(Gesture)*c.ng);if(c.nc)memcpy(oldC,c.categories.p,sizeof(Category)*c.nc);Records<int> slotsG,slotsC,orderG,orderC;if(!slotsG.reserve(c.ng)||!slotsC.reserve(c.nc)||!orderG.reserve(c.ng)||!orderC.reserve(c.nc)){freep(oldG);freep(oldC);return -1;}int ng=0,nc=0;for(int i=0;i<c.ng;i++)if(c.g[i].profile==profile)slotsG[ng++]=i;for(int i=0;i<c.nc;i++)if(c.categories[i].profile==profile)slotsC[nc++]=i;int outG=0,outC=0;for(int b=0;b<nb;b++){if(blocks[b].type==0){orderG[outG++]=blocks[b].idx;}else{int cat=blocks[b].idx;orderC[outC++]=cat;for(int i=0;i<c.ng;i++)if(oldG[i].profile==profile&&categoryIndex(c,profile,oldG[i].folder)==cat)orderG[outG++]=i;}}if(outG!=ng||outC!=nc){freep(oldG);freep(oldC);return -1;}for(int i=0;i<ng;i++)c.g[slotsG[i]]=oldG[orderG[i]];for(int i=0;i<nc;i++)c.categories[slotsC[i]]=oldC[orderC[i]];freep(oldG);freep(oldC);for(int j=0;j<nc;j++)if(orderC[j]==sourceCat)return slotsC[j];return -1;}
static bool saveReorder(Config& next){
 if(!saveconfig(next,configpath)){status(et(SAVE_FAILURE_E));return false;}
 cfg.swap(next);configValid=true;geometryDirty=firstSave=false;publish(cfg);hotkeys();status(tr(STATUS_SAVED));return true;
}
static void finishDrop(int source,const DropTarget&t){
 if(!t.valid)return;
 int top=(int)SendMessageW(ctrl(LIST),0x18e,0,0);
 Config next;if(!next.copyFrom(cfg)){status(et(MEMORY_FAILURE_E));return;}
 if(source<=-2){
  int cat=catFromData(source);if(cat<0||cat>=cfg.nc)return;
  W name[96]{};cp(name,cfg.categories[cat].name,96);
  if(reorderCategoryBlock(next,cat,t)<0||!saveReorder(next))return;
  categorySelection=categoryIndex(cfg,currentProfile(),name);selected=-1;
 }else{
  if(source<0||source>=cfg.ng)return;
  bool preserve=selected==source;int i=reorderGesture(next,source,t.gesture,t.category,t.inside,t.before);
  if(i<0||!saveReorder(next))return;
  selected=i;categorySelection=-1;
  if(preserve)cp(edit.folder,cfg.g[i].folder,96);else{edit=cfg.g[i];editfields();}
 }
 rebuildlist(false);relayout();
 int count=rowCount(ctrl(LIST));if(count>0){
  int chosen=ls(LIST);RECT bounds{};GetClientRect(ctrl(LIST),&bounds);
  int visible=maxn(1,bounds.bottom/maxn(1,(int)SendMessageW(ctrl(LIST),0x1a1,0,0)));
  top=clamp(top,0,count-1);if(chosen>=0&&chosen<top)top=chosen;else if(chosen>=top+visible)top=chosen-visible+1;SendMessageW(ctrl(LIST),0x197,top,0);
 }
}
static void finishAppDrop(int source,const DropTarget&t){
 if(!t.valid)return;
 Config next;if(!next.copyFrom(cfg)){status(et(MEMORY_FAILURE_E));return;}
 if(!moveAppNode(next,source,t.gesture,t.category,t.inside,t.before)||!saveReorder(next))return;
 if(source>=0){appId=cfg.a[source].id;appCategory=appParent(cfg,source);}
 else{appId=0;appCategory=catFromData(source);}rebuildApps();relayout();
}
static void finishExclusionDrop(int source,const DropTarget&t){
 if(!t.valid)return;
 Config next;if(!next.copyFrom(cfg)){status(et(MEMORY_FAILURE_E));return;}
 if(!moveRuleNode(next,source,t.gesture,t.category,t.inside,t.before,true)||!saveReorder(next))return;
 if(source>=0){ruleIndex=source;categorySelection=-1;rule=cfg.e[source];}
 else{ruleIndex=-1;categorySelection=catFromData(source);}rebuildlist(false,true);relayout();
}
static LR CB listEditorProc(HWND h,UINT m,WP w,LP l){bool apps=h==ctrl(APPLIST),ex=!apps&&!settings&&page==2;int id=apps?APPLIST:LIST;bool active=apps?(!settings&&page==1):(gstview()||ex);
 auto&a=listAnimation;
 if(finalListFrame==h){
  if(m==0x14)return 1;
  if(m==0xf){PAINT p{};HDC dc=BeginPaint(h,&p);bool ok=paintFinalListFrame(h,dc);EndPaint(h,&p);if(!ok){finalListFrame=nullptr;InvalidateRect(h,nullptr,0);}return 0;}
 }
 if(dragOwner==h&&dragging&&!a.committing){
  if(m==0x184||m==0x180||m==0x181||m==0x182||m==0x5||m==0x82){cancelListDrag(h,!a.settling);}
  else if(m==0x14)return 1;
  else if(m==0xf){PAINT p{};HDC dc=BeginPaint(h,&p);bool ok=paintListAnimation(h,dc);EndPaint(h,&p);if(!ok)cancelListDrag(h,!a.settling);return 0;}
  else if(m==0x318){if(paintListAnimation(h,(HDC)w))return 0;}
  else if(m==0x20a||m==0x115){if(a.settling)return 0;SendMessageW(h,0x0b,0,0);LR result=CallWindowProcW(apps?appListOld:listOld,h,m,w,l);SendMessageW(h,0x0b,1,0);RECT r{};GetClientRect(h,&r);updateDrop(h,a.pointer.x,clamp(a.pointer.y,0,maxn(0,r.bottom-1)));return result;}
 }
 if(dragOwner==h&&a.committing){if(m==0x14)return 1;if(m==0xf){PAINT p{};BeginPaint(h,&p);EndPaint(h,&p);return 0;}}
 if(m==0x205){if(dragOwner==h&&dragging)return 0;POINT p{(short)LO(l),(short)HI(l)};ClientToScreen(h,&p);(apps?contextApps:contextList)(h,(LP)((u16)p.x|((u32)(u16)p.y<<16)));return 0;}
 if(m==0x7b){(apps?contextApps:contextList)(h,l);return 0;}
 if(m==0x100&&w==0x71){if(apps)renameApp();else renameSelected();return 0;}
 if(m==0x100&&w==0x2e){if(!settings&&(!apps||ls(APPLIST)>=0))command(apps?APPDEL:DELBTN,0);return 0;}
 if(m==0x100&&w==0x1b&&dragSource!=-1&&dragOwner==h){cancelListDrag(h);return 0;}
 if(m==0x201&&active){
  if(dragOwner){HWND old=dragOwner;if(a.settling&&!a.committing)commitListAnimation(old);else cancelListDrag(old);}
  SetFocus(h);int row=rowAt(h,l),d=rowData(h,row);if(row>=0){sl(id,row);command(id,1);}else{sl(id,-1);if(ex)command(id,1);return 0;}
  if((d>=0&&d<(apps?cfg.na:ex?cfg.ne:cfg.ng))||d<=-2){dragSource=d;dragOwner=h;dragStart={(short)LO(l),(short)HI(l)};SetCapture(h);}return 0;
 }
 if(m==0x203&&active){int row=rowAt(h,l),d=rowData(h,row);cancelListDrag(h);if(row>=0){sl(id,row);if(apps||ex)command(id,2);else{command(id,1);if(d<=-2)toggleCategory(catFromData(d));}}return 0;}
 if(m==0x200&&dragSource!=-1&&dragOwner==h){int x=(short)LO(l),y=(short)HI(l);if(a.settling)return 0;if(!(w&1)){cancelListDrag(h);return 0;}if(!dragging&&(absn(x-dragStart.x)>=px(4)||absn(y-dragStart.y)>=px(4))){dragging=beginListAnimation(h);if(!dragging){cancelListDrag(h);return 0;}}if(dragging)updateDrop(h,x,y);return 0;}
 if(m==0x113&&w==71){animateListDrag(h);return 0;}
 if(m==0x202&&dragSource!=-1&&dragOwner==h){
  if(a.settling)return 0;
  if(!dragging){cancelListDrag(h);return 0;}
  updateDrop(h,(short)LO(l),(short)HI(l));if(!dropTarget.valid){cancelListDrag(h);return 0;}
  a.settling=true;a.released=GetTickCount();ReleaseCapture();return 0;
 }
 if(m==0x215||m==0x1f){if(dragSource!=-1&&dragOwner==h&&!a.committing&&(!a.settling||m==0x1f))cancelListDrag(h,m!=0x215&&!a.settling);}
 LR result=CallWindowProcW(apps?appListOld:listOld,h,m,w,l);
 // Native list boxes may preserve their old pixels on resize; our preview
 // column is right-aligned and must be painted again across the entire list.
 if(m==0x5)InvalidateRect(h,nullptr,1);
 return result;
}
static void installListSubclass(){listOld=(PROC)SetWindowLongPtrW(ctrl(LIST),-4,(ip)listEditorProc);appListOld=(PROC)SetWindowLongPtrW(ctrl(APPLIST),-4,(ip)listEditorProc);}
