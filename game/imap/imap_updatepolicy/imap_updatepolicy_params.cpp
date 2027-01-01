// imap_updatepolicy_params, native: the parameters of an update policy.

#include "game/imap/imap.h"
#include "game/imap/imap_support.h"
#include "game/obj/obj.h"
#include "core/native.h"

namespace detip::native::imap {

// imapUpdatePolicyParamsInit(params): the object parameters of an imapUpdatePolicy, a cutoff of 0, no subject and no
// visibility test. The id parameters past useParams that the original fills from its stack are cleared
// (objParamsInit).
void imapUpdatePolicyParamsInit(imapUpdatePolicyParams_s* params) {
  obj::objParamsInit(&params->__objParameters);
  params->__objParameters.size = sizeof(imapUpdatePolicyParams_s);
  SetParamsNames(&params->__objParameters, kDefUpdatePolicy, kTagUpdatePolicy);
  params->subject = nullptr;
  params->visibilityFn = nullptr;
  params->propagationCutoffValue = kDefaultFloatParameter;
}
DETIP_NATIVE(sub_824F6F48, imapUpdatePolicyParamsInit);

}  // namespace detip::native::imap
