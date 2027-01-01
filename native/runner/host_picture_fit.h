#pragma once
#include "native_scene_mode.h"
#include "raylib.h"
#include <algorithm>

namespace drakengard {
// Legacy PAL widescreen remains unchanged outside the continuous native
// preview. In that preview both render sources use the native 640x480
// canvas geometry, even during legacy fallback or menu transitions.
inline Rectangle fitGamePicture(float width,float height,bool continuousNative) noexcept {
    if(width<=0 || height<=0)return {};
    const float aspect=continuousNative?4.0f/3.0f:16.0f/9.0f;
    const float pictureWidth=std::min(width,height*aspect);
    const float pictureHeight=pictureWidth/aspect;
    return {(width-pictureWidth)*0.5f,(height-pictureHeight)*0.5f,pictureWidth,pictureHeight};
}
inline Rectangle fitGamePicture(float width,float height) noexcept {
    return fitGamePicture(width,height,nativeSceneContinuousEnabled());
}
}
