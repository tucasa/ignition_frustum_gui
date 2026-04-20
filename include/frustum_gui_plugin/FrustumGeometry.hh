#ifndef FRUSTUM_GUI_PLUGIN_FRUSTUMGEOMETRY_HH_
#define FRUSTUM_GUI_PLUGIN_FRUSTUMGEOMETRY_HH_

#include <string>
#include <vector>

#include <gz/math/Vector3.hh>

namespace frustum_gui_plugin
{
enum class FovSource
{
  kHorizontal,
  kVertical,
};

struct FrustumParameters
{
  double nearClip{0.1};
  double farClip{10.0};
  double fov{1.0471975511965976};
  double aspectRatio{1.7777777777777777};
  FovSource fovSource{FovSource::kHorizontal};
};

bool ValidateFrustumParameters(
    const FrustumParameters &_params, std::string *_error = nullptr);

double VerticalFov(const FrustumParameters &_params);

std::vector<gz::math::Vector3d> BuildFrustumLineList(
    const FrustumParameters &_params);
}  // namespace frustum_gui_plugin

#endif
