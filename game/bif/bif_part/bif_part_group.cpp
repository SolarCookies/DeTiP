// bif_part_group, native: a part with children: five lists of child parts, walked through the class table to tick them
// and to pass messages down, and the class table every group part starts from.

#include <cstddef>
#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::bif {

namespace {

constexpr uint32_t kMsgGetFactory = 462;

// The group's function table (0x83EB28A0) and whether bifPartGroupClassFuncInit has filled it (the byte at
// 0x83EB2968).
ClassFuncTable<bifPartGroupFunc_s>& GroupFuncTable() {
  static ClassFuncTable<bifPartGroupFunc_s> table{New<bifPartGroupFunc_s>(), false};
  return table;
}

// The group's constructor, destructor and message handler in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return bifPartGroup_meInstConstruct(AsPart<bifPartGroupInst_s>(inst), reinterpret_cast<const bifPartParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  bifPartGroup_meInstDestruct(AsPart<bifPartGroupInst_s>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  bifPartGroupInstMessage(AsBifPart(inst), msg);
  return 0;
}

// The part a child link belongs to (its childLink), null for no link.
bifPartInst_s* PartOfChildLink(ds::dsLinkedListNode_s* link) {
  if (link == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<bifPartInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(bifPartInst_s, childLink));
}

// The first child of a list and the child after one, through the group's class.
bifPartInst_s* FirstChild(bifPartInst_s* group, uint32_t list) {
  return PartFuncs(group)->getFirstChild(group, list);
}

bifPartInst_s* NextChild(bifPartInst_s* group, bifPartInst_s* child) {
  return PartFuncs(group)->getNextChild(group, child);
}

// The message handed to every child of every list.
void SendToEveryChild(bifPartInst_s* group, obj::objMsg_s* msg) {
  for (uint32_t list = 0; list < kChildLists; ++list) {
    for (bifPartInst_s* child = FirstChild(group, list); child != nullptr; child = NextChild(group, child)) {
      SendObjMessage(child, msg);
    }
  }
}

}  // namespace

// bifPartGroup_meGetSize(size): a group's instance and parameter sizes (192 and 192 bytes on the guest).
void bifPartGroup_meGetSize(obj::objSizeInfo_s* size) {
  size->instance = sizeof(bifPartGroupInst_s);
  size->parameters = sizeof(bifPartParams_s);
}
DETIP_NATIVE(sub_822B7848, bifPartGroup_meGetSize);

// bifPartGroupClassFuncGet(): the group's function table, filled on the first call.
obj::objFunc_s* bifPartGroupClassFuncGet() {
  ClassFuncTable<bifPartGroupFunc_s>& table = GroupFuncTable();
  return ClassFuncGet(table, [&table] { bifPartGroupClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_822B7858, bifPartGroupClassFuncGet);

// bifPartGroupClassFuncInit(funcs): the part's slots with the group's over them, in the table given (the derived groups
// fill theirs over it): its size, constructor, destructor, message handler, tick, state dump and child functions.
void bifPartGroupClassFuncInit(bifPartGroupFunc_s* funcs) {
  bifPartClassFuncInit(&funcs->__bifPartFunc);
  bifPartFunc_s& part = funcs->__bifPartFunc;
  part.__objFunc.getSize = bifPartGroup_meGetSize;
  part.__objFunc.constructor = Construct;
  part.__objFunc.destructor = Destruct;
  part.__objFunc.message = Message;
  part.tick = bifPartGroupInstTick;
  part.stateRestore = _bifPartInstStateRestore;
  part.stateDump = _bifPartGroupInstStateDump;
  part.getFirstChild = bifPartGroup_meGetFirstChild;
  part.getNextChild = bifPartGroup_meGetNextChild;
  part.addChild = bifPartGroup_meAddChild;
  part.removeChild = bifPartGroup_meRemoveChild;
  funcs->tickChildren = bifPartGroup_meTickChildren;
}
DETIP_NATIVE(sub_822B78B8, bifPartGroupClassFuncInit);

// bifPartGroup_meInstConstruct(group, params, fromStream): a new group's child lists empty. Returns 1.
int32_t bifPartGroup_meInstConstruct(bifPartGroupInst_s* group, [[maybe_unused]] const bifPartParams_s* params, int32_t fromStream) {
  if (fromStream != 0) {
    return 1;
  }
  for (ds::dsLinkedListNode_s& list : group->children) {
    list.prevPtr = nullptr;
    list.nextPtr = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_822B7968, bifPartGroup_meInstConstruct);

// bifPartGroup_meInstDestruct(group): every child taken out of its list and destroyed by the factory its owner names
// (the factory's destroy inlined: destructed, freed, one less part and one less instance).
void bifPartGroup_meInstDestruct(bifPartGroupInst_s* group) {
  bifPartInst_s* part = &group->__bifPart;
  for (uint32_t list = 0; list < kChildLists; ++list) {
    bifPartInst_s* child = FirstChild(part, list);
    while (child != nullptr) {
      bifPartInst_s* next = NextChild(part, child);
      PartFuncs(part)->removeChild(child);
      bifMsgReply_s<bifFactory_s> msg;
      avatar::avatarInst_s* owner = part->owner;
      MsgInit(&msg, kMsgGetFactory);
      msg.reply = nullptr;
      SendObjMessage(owner, &msg);
      bifFactory_s* factory = msg.reply;
      obj::objFactory_meCallDestructor(&child->inst, child->inst.defId, nullptr);
      gl::glMemFree(child);
      --factory->partsInExistanceCount;
      obj::objFactoryInstanceCount() = obj::objFactoryInstanceCount() - 1;
      child = next;
    }
  }
}
DETIP_NATIVE(sub_822B79A8, bifPartGroup_meInstDestruct);

// bifPartGroupInstTick(group): the children ticked, through the class's tick children slot.
void bifPartGroupInstTick(bifPartInst_s* group) {
  GroupFuncs(group)->tickChildren(group);
}
DETIP_NATIVE(sub_822B7AA0, bifPartGroupInstTick);

// bifPartGroupInstMessage(group, msg): the messages a group passes to its children, a stunted group's stunted message
// instead for some, then the part's own messages.
void bifPartGroupInstMessage(bifPartInst_s* group, obj::objMsg_s* msg) {
  const int32_t id = static_cast<int32_t>(msg->id);
  const uint32_t stunted = group->isStunted;
  switch (id) {
    case 11:
      bifPartGroup_meEchoMsgToChildren(group, nullptr, msg);
      break;
    case 44:
    case 160:
    case 163:
    case 167:
    case 260:
      SendToEveryChild(group, msg);
      break;
    case 373:
    case 387:
      if (stunted != 0) {
        bifPartGroupSendStuntedMsg(group);
      }
      break;
    case 422:
      if (stunted != 0) {
        bifPartGroupSendStuntedMsg(group);
      } else {
        bifPartGroup_meEchoBifMsgToChildren(group, 0, msg);
      }
      break;
    case 455:
      bifPartGroup_meEchoMsgToChildren(group, bifPartGroup_meImpactCallback, msg);
      break;
    case 467:
      bifPartGroup_meEchoMsgToChildren(group, bifPartGroup_meProjectileCallback, msg);
      break;
    case 372:
    case 374:
    case 377:
    case 380:
    case 381:
    case 382:
    case 383:
    case 390:
    case 398:
    case 410:
    case 412:
    case 414:
    case 415:
    case 416:
    case 417:
    case 424:
    case 426:
    case 427:
    case 428:
    case 429:
    case 434:
    case 435:
    case 437:
      bifPartGroup_meEchoBifMsgToChildren(group, 0, msg);
      break;
    default:
      break;
  }
  PartMessage(group, msg);
}
DETIP_NATIVE(sub_822B7AB0, bifPartGroupInstMessage);

// bifPartGroupSendStuntedMsg(group): the stunted message passed down to the children.
void bifPartGroupSendStuntedMsg(bifPartInst_s* group) {
  bifMsg_s msg;
  MsgInit(&msg, kMsgPartStunted);
  msg.value.u = 0xFFFFFFFFu;
  msg.pass = 1;
  msg.growthStage.u = 0xFFFFFFFFu;
  bifPartGroup_meEchoBifMsgToChildren(group, 0, &msg.header);
}
DETIP_NATIVE(sub_822B81D8, bifPartGroupSendStuntedMsg);

// bifPartGroup_meGetFirstChild(group, list): the first child of a list, or null.
bifPartInst_s* bifPartGroup_meGetFirstChild(bifPartInst_s* group, uint32_t list) {
  return PartOfChildLink(AsPart<bifPartGroupInst_s>(group)->children[list].nextPtr);
}
DETIP_NATIVE(sub_822B8230, bifPartGroup_meGetFirstChild);

// bifPartGroup_meGetNextChild(group, child): the child after child in its list, or null.
bifPartInst_s* bifPartGroup_meGetNextChild([[maybe_unused]] bifPartInst_s* group, bifPartInst_s* child) {
  return PartOfChildLink(child->childLink.nextPtr);
}
DETIP_NATIVE(sub_822B8250, bifPartGroup_meGetNextChild);

// bifPartGroup_meAddChild(group, child, list): the child at the end of a list, the group its parent.
void bifPartGroup_meAddChild(bifPartInst_s* group, bifPartInst_s* child, uint32_t list) {
  ds::dsLinkedListNode_s* link = &child->childLink;
  child->parent = group;
  ds::dsLinkedListNode_s* last = &AsPart<bifPartGroupInst_s>(group)->children[list];
  while (last->nextPtr) {
    last = last->nextPtr;
  }
  last->nextPtr = link;
  link->prevPtr = last;
  link->nextPtr = nullptr;
}
DETIP_NATIVE(sub_822B8268, bifPartGroup_meAddChild);

// bifPartGroup_meRemoveChild(child): the child taken out of its list.
void bifPartGroup_meRemoveChild(bifPartInst_s* child) {
  ds::dsLinkedListNode_s* link = &child->childLink;
  ds::dsLinkedListNode_s* previous = link->prevPtr;
  if (previous != nullptr) {
    previous->nextPtr = link->nextPtr;
  }
  ds::dsLinkedListNode_s* next = link->nextPtr;
  if (next != nullptr) {
    next->prevPtr = link->prevPtr;
  }
  link->prevPtr = nullptr;
  link->nextPtr = nullptr;
}
DETIP_NATIVE(sub_822B82B0, bifPartGroup_meRemoveChild);

// bifPartGroup_meTickChildren(group): every child ticked through its class.
void bifPartGroup_meTickChildren(bifPartInst_s* group) {
  for (uint32_t list = 0; list < kChildLists; ++list) {
    for (bifPartInst_s* child = FirstChild(group, list); child != nullptr; child = NextChild(group, child)) {
      PartFuncs(child)->tick(child);
    }
  }
}
DETIP_NATIVE(sub_822B82F0, bifPartGroup_meTickChildren);

// bifPartGroup_meEchoBifMsgToChildren(group, unused, msg): the message passed to each child while its pass flag stays
// set (a child clears it to stop the rest of that list).
void bifPartGroup_meEchoBifMsgToChildren(bifPartInst_s* group, [[maybe_unused]] uint32_t unused, obj::objMsg_s* msg) {
  for (uint32_t list = 0; list < kChildLists; ++list) {
    for (bifPartInst_s* child = FirstChild(group, list); child != nullptr && AsBifMsg(msg)->pass != 0; child = NextChild(group, child)) {
      SendObjMessage(child, msg);
    }
  }
}
DETIP_NATIVE(sub_822B8378, bifPartGroup_meEchoBifMsgToChildren);

// bifPartGroup_meEchoMsgToChildren(group, callback, msg): the message passed to each child, through callback when there
// is one (a callback returning 0 stops the walk).
void bifPartGroup_meEchoMsgToChildren(bifPartInst_s* group, bifPartEchoCallback callback, obj::objMsg_s* msg) {
  for (uint32_t list = 0; list < kChildLists; ++list) {
    for (bifPartInst_s* child = FirstChild(group, list); child != nullptr; child = NextChild(group, child)) {
      if (callback != nullptr) {
        if (callback(child, msg) == 0) {
          return;
        }
      } else {
        SendObjMessage(child, msg);
      }
    }
  }
}
DETIP_NATIVE(sub_822B8410, bifPartGroup_meEchoMsgToChildren);

// bifPartGroup_meImpactCallback(child, msg): the impact passed to the child; 1 while nothing has taken it.
int32_t bifPartGroup_meImpactCallback(bifPartInst_s* child, obj::objMsg_s* msg) {
  PartFuncs(child)->__objFunc.message(&child->inst, msg);
  return AsMsg<bifMsgAttacked_s>(msg)->taken == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_822B84C0, bifPartGroup_meImpactCallback);

// bifPartGroup_meProjectileCallback(child, msg): the projectile passed to the child. Returns 1.
int32_t bifPartGroup_meProjectileCallback(bifPartInst_s* child, obj::objMsg_s* msg) {
  PartFuncs(child)->__objFunc.message(&child->inst, msg);
  return 1;
}
DETIP_NATIVE(sub_822B8508, bifPartGroup_meProjectileCallback);

}  // namespace detip::native::bif
