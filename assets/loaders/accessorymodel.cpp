// The accessory model loader: an accessory model asset (a hat, a bracelet, glasses: what a pinata wears), installed
// as accessorymodel/<name>.glb by the model converter and loaded exactly as a model is (model.cpp).

#include "assets/loaders/loader.h"
#include "assets/loaders/model_loader.h"

namespace detip::native::assets {

extern const Loader kLoaderAccessorymodel;
const Loader kLoaderAccessorymodel{
    .type = "accessorymodel",
    .load = LoadModel,
};

}  // namespace detip::native::assets
