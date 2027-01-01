// imap_cellformat_params, native: the parameters of a cell format.

#include "game/imap/imap.h"
#include "game/imap/imap_support.h"
#include "game/obj/obj.h"
#include "core/native.h"

namespace detip::native::imap {

// imapCellFormatParamsInit(params): the object parameters of an imapCellFormat, a side length of 0 and no flood fill
// depths. The id parameters past useParams that the original fills from its stack are cleared (objParamsInit).
void imapCellFormatParamsInit(imapCellFormatParams_s* params) {
  obj::objParamsInit(&params->__objParameters);
  params->__objParameters.size = sizeof(imapCellFormatParams_s);
  SetParamsNames(&params->__objParameters, kDefCellFormat, kTagCellFormat);
  params->useFloodFillDepths = 0;
  params->sideLength = kDefaultFloatParameter;
}
DETIP_NATIVE(sub_824F1378, imapCellFormatParamsInit);

}  // namespace detip::native::imap
