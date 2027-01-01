// fwaudio_overdrive_limits, native: the overdrive limits' dynamic initializers of every fwaudio object file but the
// C interface's (audiosystemwrapper.cpp keeps its own). Each stage 1 file that includes AudioOverdriveFilter.h has a
// block of twelve floats and twelve initializers of its own, suffixed by the compiler's numbering; natively each block is
// kept here under its file's name with its twelve marked initializers. Nothing reads the blocks but the overdrive
// filter's own (fwaudio_overdrive_limits.h has the values).

#include "core/native.h"
#include "lib/fwaudio/fwaudio_overdrive_limits.h"

namespace detip::native::fwaudio {

namespace {

// Each object file's block, by the stage 1 file it belongs to and its suffix.
fwOverdriveLimits_s& OverdriveLimits_19() {  // audiocluster.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_3() {  // audiocueinfo.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_7() {  // audiocueinstance.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_5() {  // audiodspeffects.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_9() {  // audiolistener.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_2() {  // audiolistenermanager.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_16() {  // audiooverdrivefilter.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_10() {  // audiopathmanager.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_15() {  // audiosoundsource.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_12() {  // audiosoundsource3dline.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_11() {  // audiosoundsource3dpoint.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_13() {  // audiosoundsourcecentre.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_4() {  // audiosoundsourcemanager.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_14() {  // audiosoundsourcemulti.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_18() {  // audiosubmixvoice.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_22() {  // audiosubmixvoice3d.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_6() {  // audiosubmixvoicemanager.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_21() {  // audiosubmixvoicemulti.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_17() {  // audiosubmixvoicereverb.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_20() {  // audiosubmixvoicevolume.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_0() {  // audiosystem.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_8() {  // audioworkspace.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

fwOverdriveLimits_s& OverdriveLimits_1() {  // audioworkspacemanager.cpp
  static fwOverdriveLimits_s limits{};
  return limits;
}

}  // namespace

const fwOverdriveLimits_s& AudioOverdriveFilterLimits() {
  return OverdriveLimits_16();
}

// audiocluster.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kInputGainMin);
}
DETIP_NATIVE(sub_82B1A698, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_19);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kInputGainMax);
}
DETIP_NATIVE(sub_82B1A6D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_19);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B1A718, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_19);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B1A758, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_19);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B1A798, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_19);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B1A7D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_19);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B1A818, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_19);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B1A858, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_19);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B1A898, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_19);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B1A8D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_19);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B1A918, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_19);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_19() {
  InitOverdriveLimit(OverdriveLimits_19(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B1A958, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_19);

// audiocueinfo.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kInputGainMin);
}
DETIP_NATIVE(sub_82B17698, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_3);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kInputGainMax);
}
DETIP_NATIVE(sub_82B176D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_3);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B17718, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_3);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B17758, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_3);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B17798, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_3);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B177D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_3);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B17818, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_3);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B17858, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_3);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B17898, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_3);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B178D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_3);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B17918, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_3);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_3() {
  InitOverdriveLimit(OverdriveLimits_3(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B17958, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_3);

// audiocueinstance.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kInputGainMin);
}
DETIP_NATIVE(sub_82B18298, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_7);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kInputGainMax);
}
DETIP_NATIVE(sub_82B182D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_7);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B18318, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_7);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B18358, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_7);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B18398, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_7);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B183D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_7);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B18418, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_7);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B18458, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_7);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B18498, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_7);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B184D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_7);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B18518, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_7);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_7() {
  InitOverdriveLimit(OverdriveLimits_7(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B18558, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_7);

// audiodspeffects.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kInputGainMin);
}
DETIP_NATIVE(sub_82B17C98, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_5);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kInputGainMax);
}
DETIP_NATIVE(sub_82B17CD8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_5);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B17D18, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_5);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B17D58, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_5);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B17D98, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_5);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B17DD8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_5);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B17E18, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_5);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B17E58, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_5);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B17E98, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_5);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B17ED8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_5);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B17F18, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_5);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_5() {
  InitOverdriveLimit(OverdriveLimits_5(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B17F58, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_5);

// audiolistener.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kInputGainMin);
}
DETIP_NATIVE(sub_82B18898, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_9);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kInputGainMax);
}
DETIP_NATIVE(sub_82B188D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_9);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B18918, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_9);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B18958, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_9);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B18998, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_9);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B189D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_9);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B18A18, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_9);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B18A58, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_9);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B18A98, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_9);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B18AD8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_9);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B18B18, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_9);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_9() {
  InitOverdriveLimit(OverdriveLimits_9(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B18B58, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_9);

// audiolistenermanager.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kInputGainMin);
}
DETIP_NATIVE(sub_82B17398, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_2);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kInputGainMax);
}
DETIP_NATIVE(sub_82B173D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_2);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B17418, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_2);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B17458, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_2);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B17498, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_2);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B174D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_2);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B17518, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_2);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B17558, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_2);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B17598, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_2);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B175D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_2);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B17618, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_2);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_2() {
  InitOverdriveLimit(OverdriveLimits_2(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B17658, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_2);

// audiooverdrivefilter.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kInputGainMin);
}
DETIP_NATIVE(sub_82B19D98, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_16);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kInputGainMax);
}
DETIP_NATIVE(sub_82B19DD8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_16);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B19E18, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_16);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B19E58, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_16);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B19E98, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_16);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B19ED8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_16);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B19F18, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_16);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B19F58, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_16);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B19F98, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_16);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B19FD8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_16);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B1A018, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_16);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_16() {
  InitOverdriveLimit(OverdriveLimits_16(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B1A058, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_16);

// audiopathmanager.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kInputGainMin);
}
DETIP_NATIVE(sub_82B18B98, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_10);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kInputGainMax);
}
DETIP_NATIVE(sub_82B18BD8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_10);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B18C18, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_10);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B18C58, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_10);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B18C98, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_10);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B18CD8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_10);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B18D18, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_10);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B18D58, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_10);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B18D98, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_10);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B18DD8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_10);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B18E18, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_10);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_10() {
  InitOverdriveLimit(OverdriveLimits_10(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B18E58, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_10);

// audiosoundsource.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kInputGainMin);
}
DETIP_NATIVE(sub_82B19A98, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_15);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kInputGainMax);
}
DETIP_NATIVE(sub_82B19AD8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_15);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B19B18, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_15);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B19B58, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_15);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B19B98, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_15);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B19BD8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_15);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B19C18, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_15);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B19C58, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_15);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B19C98, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_15);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B19CD8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_15);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B19D18, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_15);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_15() {
  InitOverdriveLimit(OverdriveLimits_15(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B19D58, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_15);

// audiosoundsource3dline.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kInputGainMin);
}
DETIP_NATIVE(sub_82B19198, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_12);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kInputGainMax);
}
DETIP_NATIVE(sub_82B191D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_12);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B19218, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_12);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B19258, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_12);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B19298, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_12);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B192D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_12);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B19318, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_12);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B19358, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_12);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B19398, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_12);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B193D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_12);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B19418, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_12);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_12() {
  InitOverdriveLimit(OverdriveLimits_12(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B19458, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_12);

// audiosoundsource3dpoint.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kInputGainMin);
}
DETIP_NATIVE(sub_82B18E98, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_11);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kInputGainMax);
}
DETIP_NATIVE(sub_82B18ED8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_11);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B18F18, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_11);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B18F58, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_11);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B18F98, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_11);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B18FD8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_11);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B19018, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_11);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B19058, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_11);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B19098, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_11);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B190D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_11);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B19118, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_11);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_11() {
  InitOverdriveLimit(OverdriveLimits_11(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B19158, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_11);

// audiosoundsourcecentre.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kInputGainMin);
}
DETIP_NATIVE(sub_82B19498, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_13);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kInputGainMax);
}
DETIP_NATIVE(sub_82B194D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_13);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B19518, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_13);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B19558, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_13);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B19598, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_13);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B195D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_13);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B19618, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_13);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B19658, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_13);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B19698, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_13);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B196D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_13);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B19718, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_13);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_13() {
  InitOverdriveLimit(OverdriveLimits_13(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B19758, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_13);

// audiosoundsourcemanager.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kInputGainMin);
}
DETIP_NATIVE(sub_82B17998, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_4);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kInputGainMax);
}
DETIP_NATIVE(sub_82B179D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_4);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B17A18, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_4);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B17A58, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_4);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B17A98, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_4);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B17AD8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_4);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B17B18, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_4);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B17B58, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_4);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B17B98, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_4);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B17BD8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_4);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B17C18, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_4);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_4() {
  InitOverdriveLimit(OverdriveLimits_4(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B17C58, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_4);

// audiosoundsourcemulti.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kInputGainMin);
}
DETIP_NATIVE(sub_82B19798, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_14);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kInputGainMax);
}
DETIP_NATIVE(sub_82B197D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_14);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B19818, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_14);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B19858, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_14);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B19898, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_14);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B198D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_14);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B19918, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_14);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B19958, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_14);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B19998, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_14);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B199D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_14);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B19A18, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_14);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_14() {
  InitOverdriveLimit(OverdriveLimits_14(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B19A58, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_14);

// audiosubmixvoice.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kInputGainMin);
}
DETIP_NATIVE(sub_82B1A398, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_18);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kInputGainMax);
}
DETIP_NATIVE(sub_82B1A3D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_18);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B1A418, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_18);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B1A458, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_18);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B1A498, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_18);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B1A4D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_18);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B1A518, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_18);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B1A558, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_18);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B1A598, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_18);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B1A5D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_18);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B1A618, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_18);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_18() {
  InitOverdriveLimit(OverdriveLimits_18(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B1A658, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_18);

// audiosubmixvoice3d.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kInputGainMin);
}
DETIP_NATIVE(sub_82B1AF98, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_22);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kInputGainMax);
}
DETIP_NATIVE(sub_82B1AFD8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_22);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B1B018, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_22);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B1B058, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_22);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B1B098, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_22);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B1B0D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_22);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B1B118, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_22);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B1B158, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_22);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B1B198, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_22);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B1B1D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_22);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B1B218, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_22);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_22() {
  InitOverdriveLimit(OverdriveLimits_22(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B1B258, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_22);

// audiosubmixvoicemanager.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kInputGainMin);
}
DETIP_NATIVE(sub_82B17F98, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_6);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kInputGainMax);
}
DETIP_NATIVE(sub_82B17FD8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_6);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B18018, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_6);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B18058, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_6);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B18098, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_6);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B180D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_6);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B18118, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_6);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B18158, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_6);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B18198, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_6);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B181D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_6);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B18218, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_6);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_6() {
  InitOverdriveLimit(OverdriveLimits_6(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B18258, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_6);

// audiosubmixvoicemulti.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kInputGainMin);
}
DETIP_NATIVE(sub_82B1AC98, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_21);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kInputGainMax);
}
DETIP_NATIVE(sub_82B1ACD8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_21);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B1AD18, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_21);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B1AD58, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_21);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B1AD98, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_21);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B1ADD8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_21);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B1AE18, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_21);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B1AE58, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_21);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B1AE98, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_21);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B1AED8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_21);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B1AF18, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_21);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_21() {
  InitOverdriveLimit(OverdriveLimits_21(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B1AF58, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_21);

// audiosubmixvoicereverb.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kInputGainMin);
}
DETIP_NATIVE(sub_82B1A098, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_17);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kInputGainMax);
}
DETIP_NATIVE(sub_82B1A0D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_17);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B1A118, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_17);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B1A158, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_17);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B1A198, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_17);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B1A1D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_17);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B1A218, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_17);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B1A258, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_17);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B1A298, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_17);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B1A2D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_17);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B1A318, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_17);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_17() {
  InitOverdriveLimit(OverdriveLimits_17(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B1A358, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_17);

// audiosubmixvoicevolume.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kInputGainMin);
}
DETIP_NATIVE(sub_82B1A998, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_20);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kInputGainMax);
}
DETIP_NATIVE(sub_82B1A9D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_20);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B1AA18, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_20);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B1AA58, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_20);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B1AA98, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_20);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B1AAD8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_20);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B1AB18, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_20);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B1AB58, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_20);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B1AB98, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_20);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B1ABD8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_20);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B1AC18, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_20);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_20() {
  InitOverdriveLimit(OverdriveLimits_20(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B1AC58, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_20);

// audiosystem.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kInputGainMin);
}
DETIP_NATIVE(sub_82B16CD8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_0);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kInputGainMax);
}
DETIP_NATIVE(sub_82B16D18, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_0);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B16D58, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_0);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B16D98, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_0);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B16DD8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_0);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B16E18, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_0);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B16E58, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_0);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B16E98, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_0);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B16ED8, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_0);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B16F18, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_0);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B16F58, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_0);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_0() {
  InitOverdriveLimit(OverdriveLimits_0(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B16F98, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_0);

// audioworkspace.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kInputGainMin);
}
DETIP_NATIVE(sub_82B18598, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_8);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kInputGainMax);
}
DETIP_NATIVE(sub_82B185D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_8);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B18618, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_8);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B18658, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_8);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B18698, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_8);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B186D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_8);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B18718, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_8);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B18758, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_8);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B18798, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_8);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B187D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_8);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B18818, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_8);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_8() {
  InitOverdriveLimit(OverdriveLimits_8(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B18858, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_8);

// audioworkspacemanager.cpp

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kInputGainMin);
}
DETIP_NATIVE(sub_82B17098, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN_1);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kInputGainMax);
}
DETIP_NATIVE(sub_82B170D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX_1);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B17118, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT_1);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B17158, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN_1);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B17198, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX_1);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B171D8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT_1);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B17218, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN_1);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B17258, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX_1);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B17298, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT_1);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B172D8, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN_1);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B17318, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX_1);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_1() {
  InitOverdriveLimit(OverdriveLimits_1(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B17358, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT_1);

}  // namespace detip::native::fwaudio
