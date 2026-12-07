#include "MotionInput.h"
#include "Log.h"
#include <mutex>
#include <vector>
#include <cstring>
#include <string>
namespace motioninput {namespace {
XrInstance instance{};XrSession session{};XrSpace local{},headSpace{};XrActionSet set{};XrPath paths[2]{};XrSpace grips[2]{},aims[2]{};
XrAction grip{},aim{},trigger{},squeeze{},stick{},primary{},secondary{},menu{},stickClick{};bool initialized{};std::mutex mutex;State latest{};XrPath lastProfile[2]{};
bool Okay(XrResult r,const char* name){if(XR_FAILED(r)){Log("Motion OpenXR %s failed=%d",name,r);return false;}return true;}
XrPath Path(const char* s){XrPath path{};xrStringToPath(instance,s,&path);return path;}
bool Action(XrAction& action,const char* name,XrActionType type){XrActionCreateInfo info{XR_TYPE_ACTION_CREATE_INFO};strcpy_s(info.actionName,name);strcpy_s(info.localizedActionName,name);info.actionType=type;info.countSubactionPaths=2;info.subactionPaths=paths;return Okay(xrCreateAction(set,&info,&action),name);}
void Suggest(const char* profile,const char* kind){std::vector<XrActionSuggestedBinding> bindings;
 for(int hand=0;hand<2;++hand){std::string base=hand?"/user/hand/right":"/user/hand/left";auto add=[&](XrAction a,const char* suffix){bindings.push_back({a,Path((base+suffix).c_str())});};
  add(grip,"/input/grip/pose");add(aim,"/input/aim/pose");
  if(!strcmp(kind,"simple")){add(trigger,"/input/select/click");if(!hand)add(menu,"/input/menu/click");continue;}
  add(trigger,"/input/trigger/value");add(squeeze,!strcmp(kind,"vive")?"/input/squeeze/click":"/input/squeeze/value");
  add(stick,!strcmp(kind,"vive")?"/input/trackpad":"/input/thumbstick");add(stickClick,!strcmp(kind,"vive")?"/input/trackpad/click":"/input/thumbstick/click");
  if(!strcmp(kind,"touch")){add(primary,hand?"/input/a/click":"/input/x/click");add(secondary,hand?"/input/b/click":"/input/y/click");if(!hand)add(menu,"/input/menu/click");}
  else if(!strcmp(kind,"index")){add(primary,"/input/a/click");if(hand)add(secondary,"/input/b/click");else add(menu,"/input/b/click");}
  else add(menu,"/input/menu/click");
 }
 XrInteractionProfileSuggestedBinding info{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};info.interactionProfile=Path(profile);info.countSuggestedBindings=(uint32_t)bindings.size();info.suggestedBindings=bindings.data();Okay(xrSuggestInteractionProfileBindings(instance,&info),profile);
}
bool Pose(XrAction action,XrSpace space,XrPath hand,XrTime time,XrPosef& pose){XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};get.action=action;get.subactionPath=hand;XrActionStatePose active{XR_TYPE_ACTION_STATE_POSE};if(XR_FAILED(xrGetActionStatePose(session,&get,&active))||!active.isActive)return false;XrSpaceLocation location{XR_TYPE_SPACE_LOCATION};if(XR_FAILED(xrLocateSpace(space,local,time,&location)))return false;constexpr XrSpaceLocationFlags required=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;if((location.locationFlags&required)!=required)return false;pose=location.pose;return true;}
float Float(XrAction action,XrPath hand){XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};get.action=action;get.subactionPath=hand;XrActionStateFloat state{XR_TYPE_ACTION_STATE_FLOAT};return XR_SUCCEEDED(xrGetActionStateFloat(session,&get,&state))&&state.isActive?state.currentState:0;}
bool Bool(XrAction action,XrPath hand){XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};get.action=action;get.subactionPath=hand;XrActionStateBoolean state{XR_TYPE_ACTION_STATE_BOOLEAN};return XR_SUCCEEDED(xrGetActionStateBoolean(session,&get,&state))&&state.isActive&&state.currentState;}
}
bool Initialize(XrInstance i,XrSession s,XrSpace base,XrSpace head){instance=i;session=s;local=base;headSpace=head;paths[0]=Path("/user/hand/left");paths[1]=Path("/user/hand/right");XrActionSetCreateInfo info{XR_TYPE_ACTION_SET_CREATE_INFO};strcpy_s(info.actionSetName,"avalon_motion");strcpy_s(info.localizedActionSetName,"Avalon motion controls");if(!Okay(xrCreateActionSet(instance,&info,&set),"create action set"))return false;
 if(!Action(grip,"hand_grip",XR_ACTION_TYPE_POSE_INPUT)||!Action(aim,"hand_aim",XR_ACTION_TYPE_POSE_INPUT)||!Action(trigger,"trigger",XR_ACTION_TYPE_FLOAT_INPUT)||!Action(squeeze,"squeeze",XR_ACTION_TYPE_FLOAT_INPUT)||!Action(stick,"stick",XR_ACTION_TYPE_VECTOR2F_INPUT)||!Action(primary,"primary",XR_ACTION_TYPE_BOOLEAN_INPUT)||!Action(secondary,"secondary",XR_ACTION_TYPE_BOOLEAN_INPUT)||!Action(menu,"menu",XR_ACTION_TYPE_BOOLEAN_INPUT)||!Action(stickClick,"stick_click",XR_ACTION_TYPE_BOOLEAN_INPUT))return false;
 Suggest("/interaction_profiles/oculus/touch_controller","touch");Suggest("/interaction_profiles/valve/index_controller","index");Suggest("/interaction_profiles/htc/vive_controller","vive");Suggest("/interaction_profiles/khr/simple_controller","simple");
 for(int h=0;h<2;++h){XrActionSpaceCreateInfo space{XR_TYPE_ACTION_SPACE_CREATE_INFO};space.subactionPath=paths[h];space.poseInActionSpace.orientation.w=1;space.action=grip;if(!Okay(xrCreateActionSpace(session,&space,&grips[h]),"grip space"))return false;space.action=aim;if(!Okay(xrCreateActionSpace(session,&space,&aims[h]),"aim space"))return false;}
 XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};attach.countActionSets=1;attach.actionSets=&set;initialized=Okay(xrAttachSessionActionSets(session,&attach),"attach action set");Log("Motion action system ready=%d profiles=Touch/Index/Vive/Simple",initialized);return initialized;
}
void Sample(XrTime time,bool focused){State next{};next.time=time;next.sampleTick=GetTickCount64();next.focused=focused&&initialized;if(next.focused){XrActiveActionSet active{set,XR_NULL_PATH};XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};sync.countActiveActionSets=1;sync.activeActionSets=&active;if(XR_FAILED(xrSyncActions(session,&sync)))next.focused=false;
 if(next.focused&&headSpace){XrSpaceLocation head{XR_TYPE_SPACE_LOCATION};constexpr auto flags=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;if(XR_SUCCEEDED(xrLocateSpace(headSpace,local,time,&head))&&(head.locationFlags&flags)==flags){next.head=head.pose;next.headTracked=true;}}
 if(next.focused)for(int h=0;h<2;++h){auto& hand=next.hands[h];hand.tracked=Pose(grip,grips[h],paths[h],time,hand.grip)&&Pose(aim,aims[h],paths[h],time,hand.aim);if(!hand.tracked)continue;hand.trigger=Float(trigger,paths[h]);hand.squeeze=Float(squeeze,paths[h]);hand.primary=Bool(primary,paths[h]);hand.secondary=Bool(secondary,paths[h]);hand.menu=Bool(menu,paths[h]);hand.stickClick=Bool(stickClick,paths[h]);XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};get.action=stick;get.subactionPath=paths[h];XrActionStateVector2f state{XR_TYPE_ACTION_STATE_VECTOR2F};if(XR_SUCCEEDED(xrGetActionStateVector2f(session,&get,&state))&&state.isActive)hand.stick=state.currentState;
 XrInteractionProfileState profile{XR_TYPE_INTERACTION_PROFILE_STATE};if(XR_SUCCEEDED(xrGetCurrentInteractionProfile(session,paths[h],&profile))&&profile.interactionProfile!=lastProfile[h]){lastProfile[h]=profile.interactionProfile;char text[256]{};uint32_t count{};xrPathToString(instance,profile.interactionProfile,sizeof(text),&count,text);Log("Motion controller hand=%s profile=%s",h?"right":"left",text);}}
 }
 std::lock_guard lock(mutex);next.serial=latest.serial+1;latest=next;
}
State Read(){std::lock_guard lock(mutex);return latest;}
}
