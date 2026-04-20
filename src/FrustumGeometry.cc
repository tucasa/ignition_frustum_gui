#include "frustum_gui_plugin/FrustumGeometry.hh"

#include <cmath>
#include <string>

namespace frustum_gui_plugin
{
namespace
{
constexpr double kPi = 3.14159265358979323846;

void AppendEdge(std::vector<gz::math::Vector3d> &_points,
                const gz::math::Vector3d &_a,
                const gz::math::Vector3d &_b)
{
  _points.push_back(_a);
  _points.push_back(_b);
}
}  // namespace

bool ValidateFrustumParameters(
    const FrustumParameters &_params, std::string *_error)
{
  if (_params.nearClip <= 0.0)
  {
    if (_error)
      *_error = "near_clip must be > 0";
    return false;
  }

  if (_params.farClip <= _params.nearClip)
  {
    if (_error)
      *_error = "far_clip must be > near_clip";
    return false;
  }

  if (_params.fov <= 0.0 || _params.fov >= kPi)
  {
    if (_error)
      *_error = "fov must be in (0, pi)";
    return false;
  }

  if (_params.aspectRatio <= 0.0)
  {
    if (_error)
      *_error = "aspect_ratio must be > 0";
    return false;
  }

  return true;
}

double VerticalFov(const FrustumParameters &_params)
{
  if (_params.fovSource == FovSource::kVertical)
    return _params.fov;

  const double halfWidth = std::tan(_params.fov * 0.5);
  return 2.0 * std::atan(halfWidth / _params.aspectRatio);
}

std::vector<gz::math::Vector3d> BuildFrustumLineList(
    const FrustumParameters &_params)
{
  std::string error;
  if (!ValidateFrustumParameters(_params, &error))
    return {};

  double nearWidth = 0.0;
  double nearHeight = 0.0;
  double farWidth = 0.0;
  double farHeight = 0.0;

  if (_params.fovSource == FovSource::kHorizontal)
  {
    nearWidth = 2.0 * _params.nearClip * std::tan(_params.fov * 0.5);
    nearHeight = nearWidth / _params.aspectRatio;
    farWidth = 2.0 * _params.farClip * std::tan(_params.fov * 0.5);
    farHeight = farWidth / _params.aspectRatio;
  }
  else
  {
    nearHeight = 2.0 * _params.nearClip * std::tan(_params.fov * 0.5);
    nearWidth = nearHeight * _params.aspectRatio;
    farHeight = 2.0 * _params.farClip * std::tan(_params.fov * 0.5);
    farWidth = farHeight * _params.aspectRatio;
  }

  const double nhw = nearWidth * 0.5;
  const double nhh = nearHeight * 0.5;
  const double fhw = farWidth * 0.5;
  const double fhh = farHeight * 0.5;

  // Gazebo camera sensors use +X as the forward axis.
  const gz::math::Vector3d ntl(_params.nearClip, nhw, nhh);
  const gz::math::Vector3d ntr(_params.nearClip, -nhw, nhh);
  const gz::math::Vector3d nbr(_params.nearClip, -nhw, -nhh);
  const gz::math::Vector3d nbl(_params.nearClip, nhw, -nhh);

  const gz::math::Vector3d ftl(_params.farClip, fhw, fhh);
  const gz::math::Vector3d ftr(_params.farClip, -fhw, fhh);
  const gz::math::Vector3d fbr(_params.farClip, -fhw, -fhh);
  const gz::math::Vector3d fbl(_params.farClip, fhw, -fhh);

  std::vector<gz::math::Vector3d> points;
  points.reserve(24);

  AppendEdge(points, ntl, ntr);
  AppendEdge(points, ntr, nbr);
  AppendEdge(points, nbr, nbl);
  AppendEdge(points, nbl, ntl);

  AppendEdge(points, ftl, ftr);
  AppendEdge(points, ftr, fbr);
  AppendEdge(points, fbr, fbl);
  AppendEdge(points, fbl, ftl);

  AppendEdge(points, ntl, ftl);
  AppendEdge(points, ntr, ftr);
  AppendEdge(points, nbr, fbr);
  AppendEdge(points, nbl, fbl);

  return points;
}
}  // namespace frustum_gui_plugin
