#pragma once
#include "native_actor_scene.h"
namespace drakengard {
// No mutable span or hash-only identity enters this residency shortcut. The
// actual immutable publication owns the exact submitted spans and topology.
inline bool nativeActorImmutableGeometrySource(const std::shared_ptr<const NativeActorSceneMesh>& source,std::span<const uint8_t> bytes,const NativeMesh& mesh)noexcept{
 return source&&bytes.data()==source->bytes.data()&&bytes.size()==source->bytes.size()&&&mesh==&source->parsed.mesh;
}
inline bool nativeActorImmutableMaterialSource(const std::shared_ptr<const NativeActorSceneMaterial>& source,std::span<const uint8_t> bytes)noexcept{
 return source&&bytes.data()==source->bytes.data()&&bytes.size()==source->bytes.size();
}
}
