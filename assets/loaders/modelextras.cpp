// The model extras loader: a model's extras asset (type modelextras, the model's aid with type 69), which glModelMake
// opens beside the model when the database has one. The five in the game are the garden backgrounds' vertex paths: a
// model block with no scene graph whose only unit is the vertex path. Installed as modelextras/<name>.glb by the model
// converter and loaded exactly as a model is (model.cpp).

#include "assets/loaders/loader.h"
#include "assets/loaders/model_loader.h"

namespace detip::native::assets {

extern const Loader kLoaderModelextras;
const Loader kLoaderModelextras{
    .type = "modelextras",
    .load = LoadModel,
};

}  // namespace detip::native::assets
