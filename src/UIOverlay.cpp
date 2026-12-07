#include "UIOverlay.h"
#include "Il2Cpp.h"
#include "OpenXRBridge.h"
#include "MotionControls.h"
#include <MinHook.h>
#include <string>
#include <vector>

namespace ui {
namespace {
struct ModalModel {void* model{};void* discarded{};uintptr_t root{};bool enabled{},ready{};} modalModels[2];
void*(*quickUIState)(void*,void*);void*(*lockUIState)(void*,void*);
void RememberModal(unsigned i,void* model){
    auto& slot=modalModels[i];if(!slot.enabled||!slot.ready||!model||!motioncontrols::OnGameThread()||slot.model==model)return;
    if(slot.root)il::gchandle_free(slot.root);slot.model=model;slot.root=il::gchandle_new(model,false);
}
void* QuickUIState(void* self,void* method){auto result=quickUIState(self,method);if(result)RememberModal(0,self);return result;}
void* LockUIState(void* self,void* method){auto result=lockUIState(self,method);if(result)RememberModal(1,self);return result;}
void* texture{};ID3D11Texture2D* nativeTexture{};
void* prepare{};void* restore{};int logicalWidth{},logicalHeight{};
void* setupCamera{};void* execute{};void* draw{};void* submit{};
void* createUIList{};void* drawList{};void* drawCommands{};void* clearCommands{};int uiSubset{};
uintptr_t roots[12]{};int rootCount{};
bool attempted{},available{},rebuild{};
void(*setupHealthVignette)(void*,void*);
void* vignetteImageField{};
void* staticVignetteField{};
void* childGraphics{};
void* graphicClass{};
void* setGraphicEnabled{};
void* Root(void* object){if(object&&rootCount<12)roots[rootCount++]=il::gchandle_new(object,false);return object;}
void* Exact(void* cls,const char* name,const std::vector<std::string>& types){
    if(!cls)return nullptr;void* it{};
    while(auto m=il::class_get_methods(cls,&it)){
        if(strcmp(il::method_get_name(m),name)||il::method_get_param_count(m)!=types.size())continue;
        bool match=true;for(uint32_t i=0;i<types.size();++i)if(types[i]!=il::type_get_name(il::method_get_param(m,i)))match=false;
        if(match)return m;
    }return nullptr;
}
bool Invoke(void* method,void* object,void** args=nullptr){
    if(!method)return false;void* exception{};il::runtime_invoke(method,object,args,&exception);
    if(exception)Log("UI capture managed exception method=%s exception=%p",il::method_get_name(method),exception);
    return !exception;
}
void HideHealthVignette(void* view,void* method){
    setupHealthVignette(view,method);
    bool disabled=false;
    void* enabledArgs[]={&disabled};
    void* image{};il::field_get_value(view,vignetteImageField,&image);
    bool imageDisabled=image&&Invoke(setGraphicEnabled,image,enabledArgs);
    void* staticVignette{};il::field_get_value(view,staticVignetteField,&staticVignette);
    unsigned staticGraphicsDisabled{};
    if(staticVignette){
        bool includeInactive=true;
        void* args[]={il::type_get_object(il::class_get_type(graphicClass)),&includeInactive};
        auto graphics=static_cast<il::Array*>(il::Invoke(childGraphics,staticVignette,args));
        if(graphics&&graphics->length<=64)for(uintptr_t i=0;i<graphics->length;++i){
            if(graphics->items[i]&&Invoke(setGraphicEnabled,graphics->items[i],enabledArgs))++staticGraphicsDisabled;
        }
    }
    Log("Low-health vignette visuals disabled image=%d staticGraphics=%u",imageDisabled,staticGraphicsDisabled);
}
void ReleaseCapture(){
    Log("UI capture rebuilding after load/lost target oldNative=%p roots=%d",nativeTexture,rootCount);
    if(prepare)il::Call(prepare,"Release");if(restore)il::Call(restore,"Release");if(drawCommands)il::Call(drawCommands,"Release");
    if(texture&&*(void**)((char*)texture+sizeof(il::Object))){
        auto destroy=il::Find("UnityEngine","Object","Destroy",1);void* args[]={texture};if(destroy)il::Invoke(destroy,nullptr,args);
    }
    for(int i=0;i<rootCount;++i){if(roots[i])il::gchandle_free(roots[i]);roots[i]=0;}
    rootCount=0;texture=prepare=restore=drawCommands=nullptr;nativeTexture=nullptr;logicalWidth=logicalHeight=0;attempted=available=false;
}
void AuditCanvases(){
    auto cls=il::Class("UnityEngine","Canvas");if(!cls)return;
    auto method=Exact(il::Class("UnityEngine","Resources"),"FindObjectsOfTypeAll",{"System.Type"});
    auto type=il::type_get_object(il::class_get_type(cls));void* args[]={type};
    auto canvases=(il::Array*)il::Invoke(method,nullptr,args);
    Log("UI root canvas audit count=%llu",canvases?canvases->length:0);
    if(!canvases||canvases->length>512)return;
    for(uintptr_t i=0;i<canvases->length;++i){
        auto canvas=canvases->items[i];
        if(!il::Value<bool>(il::Call(canvas,"get_isRootCanvas")))continue;
        auto text=(char*)il::Call(canvas,"get_name");std::string name;
        if(text){int n=*(int*)(text+sizeof(il::Object));auto chars=(wchar_t*)(text+sizeof(il::Object)+4);if(n>0&&n<256)for(int j=0;j<n;++j)name+=chars[j]<128?(char)chars[j]:'?';}
        Log("UI root name=%s active=%d mode=%d display=%d order=%d camera=%p",name.c_str(),il::Value<bool>(il::Call(canvas,"get_isActiveAndEnabled")),il::Value<int>(il::Call(canvas,"get_renderMode")),il::Value<int>(il::Call(canvas,"get_targetDisplay")),il::Value<int>(il::Call(canvas,"get_sortingOrder")),il::Call(canvas,"get_worldCamera"));
    }
}
bool Initialize(void* camera){
    auto ctx=il::Class("UnityEngine.Rendering","ScriptableRenderContext");
    auto cb=il::Class("UnityEngine.Rendering","CommandBuffer");
    auto rt=il::Class("UnityEngine","RenderTexture");
    auto identifier=il::Class("UnityEngine.Rendering","RenderTargetIdentifier");
    setupCamera=Exact(ctx,"SetupCameraProperties",{"UnityEngine.Camera","System.Boolean"});
    execute=Exact(ctx,"ExecuteCommandBuffer",{"UnityEngine.Rendering.CommandBuffer"});
    draw=Exact(ctx,"DrawUIOverlay",{"UnityEngine.Camera"});submit=Exact(ctx,"Submit",{});
    createUIList=Exact(ctx,"CreateUIOverlayRendererList",{"UnityEngine.Camera","UnityEngine.Rendering.UISubset"});
    drawList=Exact(cb,"DrawRendererList",{"UnityEngine.Rendering.RendererList"});clearCommands=Exact(cb,"Clear",{});
    auto subsetClass=il::Class("UnityEngine.Rendering","UISubset");auto subsetAll=subsetClass?il::class_get_field_from_name(subsetClass,"All"):nullptr;
    if(subsetAll)il::field_static_get_value(subsetAll,&uiSubset);
    bool rendererListPath=createUIList&&drawList&&clearCommands&&subsetAll;
    auto ctor=Exact(rt,".ctor",{"System.Int32","System.Int32","System.Int32","UnityEngine.RenderTextureFormat","UnityEngine.RenderTextureReadWrite"});
    auto cbCtor=Exact(cb,".ctor",{});auto setTarget=Exact(cb,"SetRenderTarget",{"UnityEngine.Rendering.RenderTargetIdentifier"});
    auto clear=Exact(cb,"ClearRenderTarget",{"System.Boolean","System.Boolean","UnityEngine.Color","System.Single"});
    auto viewport=Exact(cb,"SetViewport",{"UnityEngine.Rect"});
    auto textureIdCtor=Exact(identifier,".ctor",{"UnityEngine.Texture"});
    auto cameraIdCtor=Exact(identifier,".ctor",{"UnityEngine.Rendering.BuiltinRenderTextureType"});
    auto getNative=(void*(*)(void*))il::resolve_icall("UnityEngine.Texture::GetNativeTexturePtr_Injected");
    if(!ctx||!cb||!rt||!identifier||!setupCamera||!execute||(!draw&&!rendererListPath)||!submit||!ctor||!cbCtor||!setTarget||!clear||!viewport||!textureIdCtor||!cameraIdCtor||!getNative){Log("UI capture APIs missing setup=%d execute=%d draw=%d list=%d submit=%d",setupCamera!=nullptr,execute!=nullptr,draw!=nullptr,rendererListPath,submit!=nullptr);return false;}
    auto size=(int(*)(void*,uint32_t*))GetProcAddress(GetModuleHandleW(L"GameAssembly.dll"),"il2cpp_class_value_size");uint32_t align{};
    if(!size||size(ctx,&align)!=8||size(identifier,&align)!=40){Log("UI capture value-type layout mismatch");return false;}
    int w=il::Value<int>(il::Call(camera,"get_pixelWidth")),h=il::Value<int>(il::Call(camera,"get_pixelHeight"));
    if(w<320||h<200||w>7680||h>4320){Log("UI capture unexpected logical size %dx%d",w,h);return false;}
    int depth=24,format=0,rw=2;texture=Root(il::object_new(rt));void* textureArgs[]={&w,&h,&depth,&format,&rw};
    if(!Invoke(ctor,texture,textureArgs))return false;
    // Keep this native Unity object alive across UnloadUnusedAssets, as with
    // the accepted eye render textures. A managed GC handle alone is insufficient.
    int hide=61;void* hideArgs[]={&hide};il::Call(texture,"set_hideFlags",1,hideArgs);
    void* nameArgs[]={il::string_new("AvalonVR_UI")};il::Call(texture,"set_name",1,nameArgs);il::Call(texture,"Create");
    nativeTexture=(ID3D11Texture2D*)getNative(*(void**)((char*)texture+0x10));if(!nativeTexture)return false;
    prepare=Root(il::object_new(cb));restore=Root(il::object_new(cb));
    if(!Invoke(cbCtor,prepare)||!Invoke(cbCtor,restore))return false;
    if(!draw){drawCommands=Root(il::object_new(cb));if(!Invoke(cbCtor,drawCommands))return false;Log("UI capture uses renderer list subset=%d",uiSubset);}
    auto textureId=Root(il::object_new(identifier));auto cameraId=Root(il::object_new(identifier));
    void* idArgs[]={texture};int cameraTarget=2;void* cameraArgs[]={&cameraTarget};
    if(!Invoke(textureIdCtor,il::object_unbox(textureId),idArgs)||!Invoke(cameraIdCtor,il::object_unbox(cameraId),cameraArgs))return false;
    void* bindArgs[]={il::object_unbox(textureId)};void* restoreArgs[]={il::object_unbox(cameraId)};
    struct Rect {float x,y,w,h;} rect{0,0,(float)w,(float)h};struct Color {float r,g,b,a;} transparent{};
    bool yes=true;float farDepth=1;void* clearArgs[]={&yes,&yes,&transparent,&farDepth};void* viewportArgs[]={&rect};
    if(!Invoke(setTarget,prepare,bindArgs)||!Invoke(clear,prepare,clearArgs)||!Invoke(viewport,prepare,viewportArgs)||!Invoke(setTarget,restore,restoreArgs)||!Invoke(viewport,restore,viewportArgs))return false;
    logicalWidth=w;logicalHeight=h;AuditCanvases();Log("UI transparent capture prepared %dx%d native=%p",w,h,nativeTexture);return true;
}
}
void InstallModalScreens(){
    auto module=GetModuleHandleW(L"GameAssembly.dll");
    auto fieldType=(void*(*)(void*))GetProcAddress(module,"il2cpp_field_get_type");
    auto returnType=(void*(*)(void*))GetProcAddress(module,"il2cpp_method_get_return_type");
    auto ini=modulePath.parent_path()/L"AvalonVR.ini";
    for(unsigned i=0;i<2;++i){
        auto& slot=modalModels[i];slot.enabled=GetPrivateProfileIntW(L"UI",i?L"VirtualLockpicking":L"VirtualQuickSelect",1,ini.c_str())!=0;
        auto cls=il::Class(i?"Awaken.TG.Main.Locations.Actions.Lockpicking":"Awaken.TG.Main.Heroes.CharacterSheet.QuickUseWheels",i?"LockpickingInteraction":"QuickUseWheelUI");
        auto getter=Exact(cls,"get_UIState",{});auto pointer=getter?((il::Method*)getter)->pointer:nullptr;
        for(auto parent=cls;parent&&!slot.discarded;parent=il::class_get_parent(parent))slot.discarded=il::class_get_field_from_name(parent,"<WasDiscarded>k__BackingField");
        bool ready=slot.enabled&&pointer&&(uintptr_t)pointer-(uintptr_t)module==(i?0x71377a0:0x75dc890)&&fieldType&&returnType&&slot.discarded&&
            !strcmp(il::type_get_name(fieldType(slot.discarded)),"System.Boolean")&&
            !strcmp(il::type_get_name(returnType(getter)),"Awaken.TG.MVC.UI.Handlers.States.UIState");
        if(ready){auto c=MH_CreateHook(pointer,i?(void*)&LockUIState:(void*)&QuickUIState,i?(void**)&lockUIState:(void**)&quickUIState);ready=c==MH_OK&&MH_EnableHook(pointer)==MH_OK;}
        slot.ready=ready;Log("Native virtual screen kind=%s enabled=%d lifecycleReady=%d",i?"Lockpicking":"Quick select",slot.enabled,slot.ready);
    }
}
modalscreen::Kind VirtualScreen(){
    // These UI models exist for the native interaction and are discarded on
    // close. Their merged UIState can have no owner ID, so observe the actual
    // model's UIState getter and lifetime instead of guessing from the cursor.
    bool active[2]{};
    for(unsigned i=0;i<2;++i){auto& slot=modalModels[i];if(!slot.ready||!slot.model)continue;
        bool discarded{};il::field_get_value(slot.model,slot.discarded,&discarded);
        if(discarded){if(slot.root)il::gchandle_free(slot.root);slot.root=0;slot.model=nullptr;}
        else active[i]=true;
    }
    return active[1]?modalscreen::Kind::Lockpicking:active[0]?modalscreen::Kind::QuickSelect:modalscreen::Kind::None;
}
bool MenuActive(){
    if(VirtualScreen()!=modalscreen::Kind::None)return true;
    static auto frameMethod=il::Find("UnityEngine","Time","get_frameCount",0);
    static int cachedFrame=-1;
    static bool cachedMenu{};
    int frame=il::Value<int>(il::Invoke(frameMethod));
    if(frame==cachedFrame)return cachedMenu;
    cachedFrame=frame;

    static auto stackClass=il::Class("Awaken.TG.MVC.UI.Handlers.States","UIStateStack");
    static auto stateClass=il::Class("Awaken.TG.MVC.UI.Handlers.States","UIState");
    static auto stackGetter=Exact(stackClass,"get_Instance",{});
    static auto stateField=stackClass?il::class_get_field_from_name(stackClass,"<State>k__BackingField"):nullptr;
    static auto selectionField=stateClass?il::class_get_field_from_name(stateClass,"<SelectionLayer>k__BackingField"):nullptr;
    static auto mapGetter=Exact(stateClass,"get_IsMapInteractive",{});
    static bool nativeReady=[](){
        auto module=reinterpret_cast<uintptr_t>(GetModuleHandleW(L"GameAssembly.dll"));
        auto fieldType=reinterpret_cast<void*(*)(void*)>(GetProcAddress(reinterpret_cast<HMODULE>(module),"il2cpp_field_get_type"));
        bool ready=stackGetter&&stateField&&selectionField&&mapGetter&&fieldType&&
            reinterpret_cast<uintptr_t>(static_cast<il::Method*>(stackGetter)->pointer)==module+0x78d0ea0&&
            reinterpret_cast<uintptr_t>(static_cast<il::Method*>(mapGetter)->pointer)==module+0x78ce680&&
            il::field_get_offset(stateField)==176&&il::field_get_offset(selectionField)==44&&
            !std::strcmp(il::type_get_name(fieldType(stateField)),"Awaken.TG.MVC.UI.Handlers.States.UIState")&&
            !std::strcmp(il::type_get_name(fieldType(selectionField)),"System.Int32");
        Log("Native menu state available=%d; modal selection and map input determine menu placement",ready);
        return ready;
    }();
    bool modal{};
    if(nativeReady){
        void* exception{};
        auto stack=il::runtime_invoke(stackGetter,nullptr,nullptr,&exception);
        if(stack&&!exception){
            void* state{};il::field_get_value(stack,stateField,&state);
            if(state){
                int selection{};il::field_get_value(state,selectionField,&selection);
                auto interactive=il::runtime_invoke(mapGetter,state,nullptr,&exception);
                if(interactive&&!exception)modal=selection>0||!il::Value<bool>(interactive);
            }
        }
    }
    static auto cursor=il::Find("UnityEngine","Cursor","get_visible",0);
    static auto lock=il::Find("UnityEngine","Cursor","get_lockState",0);
    cachedMenu=modal||(il::Value<bool>(il::Invoke(cursor))&&il::Value<int>(il::Invoke(lock))!=1);
    return cachedMenu;
}
void InstallHealthVignetteHook(){
    auto ini=modulePath.parent_path()/L"AvalonVR.ini";
    if(!GetPrivateProfileIntW(L"UI",L"HideLowHealthVignette",1,ini.c_str()))return;
    auto cls=il::Class("Awaken.TG.Main.Heroes.HUD","VCHeroHealthVignette");
    auto method=Exact(cls,"SetupHealthVignette",{});
    auto target=method?static_cast<il::Method*>(method)->pointer:nullptr;
    auto module=GetModuleHandleW(L"GameAssembly.dll");
    constexpr uint8_t prefix[]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18};
    vignetteImageField=cls?il::class_get_field_from_name(cls,"healthVignette"):nullptr;
    staticVignetteField=cls?il::class_get_field_from_name(cls,"staticHealthVignette"):nullptr;
    auto fieldType=reinterpret_cast<void*(*)(void*)>(GetProcAddress(module,"il2cpp_field_get_type"));
    childGraphics=Exact(il::Class("UnityEngine","GameObject"),"GetComponentsInChildren",{"System.Type","System.Boolean"});
    graphicClass=il::Class("UnityEngine.UI","Graphic");
    setGraphicEnabled=Exact(il::Class("UnityEngine","Behaviour"),"set_enabled",{"System.Boolean"});
    if(!target||reinterpret_cast<uintptr_t>(target)-reinterpret_cast<uintptr_t>(module)!=0x75745f0||
       std::memcmp(target,prefix,sizeof(prefix))||!fieldType||!vignetteImageField||!staticVignetteField||
       il::field_get_offset(vignetteImageField)!=64||il::field_get_offset(staticVignetteField)!=72||
       std::strcmp(il::type_get_name(fieldType(vignetteImageField)),"UnityEngine.UI.Image")||
       std::strcmp(il::type_get_name(fieldType(staticVignetteField)),"UnityEngine.GameObject")||
       !childGraphics||!graphicClass||!setGraphicEnabled){
        Log("Low-health vignette visual hook unavailable");
        return;
    }
    auto create=MH_CreateHook(target,&HideHealthVignette,reinterpret_cast<void**>(&setupHealthVignette));
    auto enable=create==MH_OK?MH_EnableHook(target):MH_ERROR_NOT_CREATED;
    Log("Low-health vignette visual hook=%d/%d",create,enable);
}
void Render(void* context,void* camera,uint64_t frameId,const NativeAimUIState& aim,Vec3 target,Quat orientation){
    if(!context||!camera)return;
    if(texture&&(!*(void**)((char*)texture+sizeof(il::Object))||!il::Value<bool>(il::Call(texture,"IsCreated"))))rebuild=true;
    if(rebuild){rebuild=false;ReleaseCapture();auto refresh=il::Find("UnityEngine","Canvas","ForceUpdateCanvases",0);if(refresh)il::Invoke(refresh);}
    if(!attempted){attempted=true;available=Initialize(camera);}
    if(!available)return;
    // ScriptableRenderContext is an eight-byte value type. The HDRP hook receives
    // its native context by value; runtime_invoke expects the unboxed receiver.
    void* ctx=context;bool stereo=false;void* setupArgs[]={camera,&stereo};void* cameraArgs[]={camera};void* prepareArgs[]={prepare};void* restoreArgs[]={restore};
    bool ok=Invoke(setupCamera,&ctx,setupArgs)&&Invoke(execute,&ctx,prepareArgs);
    if(ok&&draw)ok=Invoke(draw,&ctx,cameraArgs);
    else if(ok){
        // Renderer-list handles are frame-local: create and record a fresh list,
        // never retain the initial loading screen's handle across frames/loads.
        void* listArgs[]={camera,&uiSubset};void* exception{};auto list=il::runtime_invoke(createUIList,&ctx,listArgs,&exception);
        ok=list&&!exception&&Invoke(clearCommands,drawCommands);
        if(ok){void* args[]={il::object_unbox(list)};ok=Invoke(drawList,drawCommands,args);}
        if(ok){void* args[]={drawCommands};ok=Invoke(execute,&ctx,args);}
    }
    bool restored=Invoke(execute,&ctx,restoreArgs);bool submitted=Invoke(submit,&ctx);
    if(!ok||!restored||!submitted){available=false;Log("UI transparent capture disabled after invocation failure");return;}
    xr::PublishUI(nativeTexture,frameId);
    if(aim.visible)xr::PublishAimUI(nativeTexture,frameId,aim.pixelX,aim.pixelY,target,orientation,logicalWidth,aim.minX,aim.minY,aim.maxX,aim.maxY);
    static bool reported{};if(!reported){reported=true;Log("UI transparent draw queued frame=%llu",frameId);}
}
void ResetAfterLoad(){rebuild=true;Log("UI capture invalidated for hero/load transition");}
}
