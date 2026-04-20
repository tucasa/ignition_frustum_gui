#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include <gz/math/Helpers.hh>

#include "frustum_gui_plugin/FrustumGeometry.hh"

namespace
{
bool NearlyEqual(double _a, double _b, double _eps = 1e-9)
{
  return std::abs(_a - _b) <= _eps;
}

void Expect(bool _condition, const std::string &_message)
{
  if (!_condition)
  {
    std::cerr << _message << std::endl;
    std::exit(EXIT_FAILURE);
  }
}
}  // namespace

int main()
{
  using namespace frustum_gui_plugin;

  FrustumParameters params;
  params.nearClip = 1.0;
  params.farClip = 2.0;
  params.fov = 3.14159265358979323846 * 0.5;
  params.aspectRatio = 2.0;
  params.fovSource = FovSource::kHorizontal;

  std::string error;
  Expect(ValidateFrustumParameters(params, &error), error);

  const auto points = BuildFrustumLineList(params);
  Expect(points.size() == 24u, "Expected 24 points for 12 line segments");

  Expect(NearlyEqual(points[0].X(), 1.0), "Unexpected near top-left x");
  Expect(NearlyEqual(points[0].Y(), 1.0), "Unexpected near top-left y");
  Expect(NearlyEqual(points[0].Z(), 0.5), "Unexpected near top-left z");

  Expect(NearlyEqual(points[8].X(), 2.0), "Unexpected far top-left x");
  Expect(NearlyEqual(points[8].Y(), 2.0), "Unexpected far top-left y");
  Expect(NearlyEqual(points[8].Z(), 1.0), "Unexpected far top-left z");

  FrustumParameters invalid = params;
  invalid.farClip = invalid.nearClip;
  Expect(!ValidateFrustumParameters(invalid, &error),
         "Expected invalid params when far == near");

  FrustumParameters vertical = params;
  vertical.fov = VerticalFov(params);
  vertical.fovSource = FovSource::kVertical;
  const auto verticalPoints = BuildFrustumLineList(vertical);
  Expect(verticalPoints.size() == 24u, "Vertical FOV build failed");
  Expect(NearlyEqual(verticalPoints[0].X(), points[0].X()),
         "Vertical/HFOV conversion changed x");
  Expect(NearlyEqual(verticalPoints[0].Y(), points[0].Y()),
         "Vertical/HFOV conversion changed y");
  Expect(NearlyEqual(verticalPoints[0].Z(), points[0].Z()),
         "Vertical/HFOV conversion changed z");

  return EXIT_SUCCESS;
}
