#include "frustum_gui_plugin/FrustumGuiPlugin.hh"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <limits>
#include <sstream>
#include <utility>

#include <QMetaObject>
#include <QColor>
#include <QQmlContext>

#include <gz/common/Console.hh>
#include <gz/gui/Application.hh>
#include <gz/gui/GuiEvents.hh>
#include <gz/gui/MainWindow.hh>
#include <gz/gui/Plugin.hh>
#include <gz/plugin/Register.hh>
#include <gz/rendering/RenderingIface.hh>
#include <gz/sim/Util.hh>
#include <gz/sim/components/Camera.hh>
#include <gz/sim/components/Name.hh>
#include <gz/sim/components/RgbdCamera.hh>
#include <gz/sim/components/Sensor.hh>
#include <sdf/Camera.hh>

namespace frustum_gui_plugin
{
namespace
{
std::string ToLower(std::string _value)
{
  std::transform(_value.begin(), _value.end(), _value.begin(),
      [](unsigned char _c)
      {
        return static_cast<char>(std::tolower(_c));
      });
  return _value;
}

std::string ColorKey(const gz::math::Color &_color)
{
  std::ostringstream stream;
  stream << _color.R() << "," << _color.G() << ","
         << _color.B() << "," << _color.A();
  return stream.str();
}

QString ColorHex(const gz::math::Color &_color)
{
  return QColor::fromRgbF(
      _color.R(), _color.G(), _color.B(), _color.A()).name(QColor::HexRgb);
}

constexpr double kPi = 3.14159265358979323846;

double HorizontalFov(const FrustumParameters &_params)
{
  if (_params.fovSource == FovSource::kHorizontal)
    return _params.fov;

  const double halfHeight = std::tan(_params.fov * 0.5);
  return 2.0 * std::atan(halfHeight * _params.aspectRatio);
}

double RadiansToDegrees(double _radians)
{
  return _radians * 180.0 / kPi;
}

double CylinderDiameter(double _lineWidth)
{
  return std::max(0.0025, 0.005 * _lineWidth);
}

gz::math::Pose3d EdgePose(
    const gz::math::Vector3d &_start,
    const gz::math::Vector3d &_end)
{
  const auto direction = _end - _start;
  const auto length = direction.Length();
  if (length <= std::numeric_limits<double>::epsilon())
    return gz::math::Pose3d(_start, gz::math::Quaterniond::Identity);

  gz::math::Quaterniond rotation;
  rotation.From2Axes(gz::math::Vector3d::UnitZ, direction / length);
  return gz::math::Pose3d((_start + _end) * 0.5, rotation);
}
}  // namespace

FrustumGuiPlugin::FrustumGuiPlugin()
{
  this->title = "Camera FOV Frustum";
  this->setObjectName("Camera FOV Frustum");
}

FrustumGuiPlugin::~FrustumGuiPlugin()
{
  this->ResetVisuals();
}

QVariantList FrustumGuiPlugin::Cameras() const
{
  std::lock_guard<std::mutex> lock(this->mutex);
  return this->cameraList;
}

int FrustumGuiPlugin::CameraCount() const
{
  std::lock_guard<std::mutex> lock(this->mutex);
  return static_cast<int>(this->cameraList.size());
}

QVariantMap FrustumGuiPlugin::CameraAt(int _index) const
{
  std::lock_guard<std::mutex> lock(this->mutex);
  if (_index < 0 ||
      static_cast<std::size_t>(_index) >= this->cameraList.size())
  {
    return {};
  }

  return this->cameraList[static_cast<std::size_t>(_index)].toMap();
}

void FrustumGuiPlugin::SetCameraChecked(qulonglong _entity, bool _checked)
{
  bool changed = false;
  {
    std::lock_guard<std::mutex> lock(this->mutex);
    auto iter = this->cameras.find(static_cast<ignition::gazebo::Entity>(_entity));
    if (iter == this->cameras.end())
      return;

    if (iter->second.checked != _checked)
    {
      iter->second.checked = _checked;
      iter->second.snapshot.visible = _checked;
      changed = true;
    }
  }

  if (changed)
    this->QueueCameraListRefresh();
}

void FrustumGuiPlugin::SetCameraColor(
    qulonglong _entity, const QString &_color)
{
  const QColor qColor(_color);
  if (!qColor.isValid())
    return;

  bool changed = false;
  {
    std::lock_guard<std::mutex> lock(this->mutex);
    auto iter = this->cameras.find(static_cast<ignition::gazebo::Entity>(_entity));
    if (iter == this->cameras.end())
      return;

    const auto nextColor = gz::math::Color(
        qColor.redF(), qColor.greenF(), qColor.blueF(),
        iter->second.snapshot.color.A());
    if (iter->second.snapshot.color != nextColor)
    {
      iter->second.snapshot.color = nextColor;
      iter->second.snapshot.geometryRevision++;
      changed = true;
    }
  }

  if (changed)
    this->QueueCameraListRefresh();
}

void FrustumGuiPlugin::SetCameraLineWidth(
    qulonglong _entity, double _lineWidth)
{
  const double clamped = std::clamp(_lineWidth, 1.0, 10.0);

  bool changed = false;
  {
    std::lock_guard<std::mutex> lock(this->mutex);
    auto iter = this->cameras.find(static_cast<ignition::gazebo::Entity>(_entity));
    if (iter == this->cameras.end())
      return;

    if (std::abs(iter->second.snapshot.lineWidth - clamped) > 1e-9)
    {
      iter->second.snapshot.lineWidth = clamped;
      changed = true;
    }
  }

  if (changed)
    this->QueueCameraListRefresh();
}

void FrustumGuiPlugin::LoadConfig(const tinyxml2::XMLElement *_pluginElem)
{
  this->EnsureQmlContextBinding();

  if (!_pluginElem)
  {
    ignwarn << "[FrustumGuiPlugin] Empty plugin config, using defaults."
            << std::endl;
    this->InstallEventFilters();
    return;
  }

  this->config.cameraName = ParseString(_pluginElem, "camera_name");
  this->config.topicName = ParseString(_pluginElem, "topic_name");
  this->config.entityName = ParseString(_pluginElem, "entity_name");
  this->config.visible = ParseBool(_pluginElem, "visible", true);

  bool parsedHfov = false;
  bool parsedVfov = false;
  const double hfov = ParseDouble(_pluginElem, "hfov", 0.0, &parsedHfov);
  const double vfov = ParseDouble(_pluginElem, "vfov", 0.0, &parsedVfov);
  if (parsedVfov)
  {
    this->config.geometry.fov = vfov;
    this->config.geometry.fovSource = FovSource::kVertical;
    this->config.hasFov = true;
  }
  else if (parsedHfov)
  {
    this->config.geometry.fov = hfov;
    this->config.geometry.fovSource = FovSource::kHorizontal;
    this->config.hasFov = true;
  }

  this->config.geometry.nearClip = ParseDouble(
      _pluginElem, "near_clip", this->config.geometry.nearClip,
      &this->config.hasNearClip);
  this->config.geometry.farClip = ParseDouble(
      _pluginElem, "far_clip", this->config.geometry.farClip,
      &this->config.hasFarClip);
  this->config.geometry.aspectRatio = ParseDouble(
      _pluginElem, "aspect_ratio", this->config.geometry.aspectRatio,
      &this->config.hasAspectRatio);

  auto colorText = ParseString(_pluginElem, "color");
  gz::math::Color parsedColor = this->config.color;
  if (!colorText.empty() && !ParseColor(colorText, parsedColor))
  {
    ignwarn << "[FrustumGuiPlugin] Invalid color, expected 'r g b'."
            << std::endl;
  }
  parsedColor.A(ParseDouble(_pluginElem, "alpha", parsedColor.A()));
  this->config.color = parsedColor;

  auto frame = ToLower(ParseString(_pluginElem, "frame_convention", "optical"));
  this->config.frameConvention =
      frame == "link" ? FrameConvention::kLink : FrameConvention::kOptical;

  auto poseOffsetText = ParseString(_pluginElem, "pose_offset");
  if (!poseOffsetText.empty())
  {
    gz::math::Pose3d pose;
    if (ParsePose(poseOffsetText, pose))
      this->config.poseOffset = pose;
    else
      ignwarn << "[FrustumGuiPlugin] Invalid pose_offset, expected 6 scalars."
              << std::endl;
  }

  ignmsg << "[FrustumGuiPlugin] Loaded."
         << " camera_name=[" << this->config.cameraName << "]"
         << " topic_name=[" << this->config.topicName << "]"
         << " entity_name=[" << this->config.entityName << "]"
         << std::endl;

  this->InstallEventFilters();
}

void FrustumGuiPlugin::Update(const ignition::gazebo::UpdateInfo &,
                              ignition::gazebo::EntityComponentManager &_ecm)
{
  this->EnsureQmlContextBinding();
  this->RefreshCameraStates(_ecm);
}

bool FrustumGuiPlugin::eventFilter(QObject *_obj, QEvent *_event)
{
  if (_event && _event->type() == ignition::gui::events::PreRender::kType)
    this->OnPreRender();

  return QObject::eventFilter(_obj, _event);
}

void FrustumGuiPlugin::ApplyPendingCameraList()
{
  QVariantList nextList;
  {
    std::lock_guard<std::mutex> lock(this->mutex);
    this->cameraListRefreshQueued = false;
    nextList = this->pendingCameraList;
  }

  {
    std::lock_guard<std::mutex> lock(this->mutex);
    if (this->cameraList == nextList)
      return;
    this->cameraList = std::move(nextList);
  }

  emit CamerasChanged();
}

void FrustumGuiPlugin::InstallEventFilters()
{
  this->EnsureQmlContextBinding();

  auto *app = ignition::gui::App();
  if (app && !this->appFilterInstalled)
  {
    app->installEventFilter(this);
    this->appFilterInstalled = true;
  }

  if (app && !this->windowFilterInstalled)
  {
    auto *window = app->findChild<ignition::gui::MainWindow *>();
    if (window)
    {
      window->installEventFilter(this);
      this->windowFilterInstalled = true;
    }
  }
}

void FrustumGuiPlugin::OnPreRender()
{
  this->InstallEventFilters();

  if (!this->EnsureScene())
    return;

  std::lock_guard<std::mutex> lock(this->mutex);

  for (auto &visual : this->visualsPendingDestroy)
  {
    if (this->scene && visual)
      this->scene->DestroyVisual(visual, true);
  }
  this->visualsPendingDestroy.clear();

  for (auto &[entity, cameraState] : this->cameras)
  {
    (void)entity;

    if (!cameraState.snapshot.valid || !cameraState.checked)
    {
      if (cameraState.visual)
        cameraState.visual->SetVisible(false);
      continue;
    }

    if (!this->EnsureRenderObjects(cameraState))
      continue;

    if (cameraState.renderedGeometryRevision !=
            cameraState.snapshot.geometryRevision ||
        cameraState.renderedColorKey != ColorKey(cameraState.snapshot.color) ||
        std::abs(cameraState.renderedLineWidth -
                 cameraState.snapshot.lineWidth) > 1e-9)
    {
      this->UpdateEdgeVisuals(cameraState);
    }

    if (cameraState.visual)
    {
      cameraState.visual->SetLocalPose(cameraState.snapshot.worldPose);
      cameraState.visual->SetVisible(true);
    }
  }
}

void FrustumGuiPlugin::ResetVisuals()
{
  std::lock_guard<std::mutex> lock(this->mutex);

  if (this->scene)
  {
    for (auto &[entity, cameraState] : this->cameras)
    {
      (void)entity;
      if (cameraState.visual)
        this->scene->DestroyVisual(cameraState.visual, true);
      cameraState.visual.reset();
      cameraState.material.reset();
      cameraState.edgeVisuals.clear();
      cameraState.renderedGeometryRevision = 0;
      cameraState.renderedColorKey.clear();
      cameraState.markerCreationFailed = false;
    }

    for (auto &visual : this->visualsPendingDestroy)
    {
      if (visual)
        this->scene->DestroyVisual(visual, true);
    }
  }

  this->visualsPendingDestroy.clear();
  this->scene.reset();
}

bool FrustumGuiPlugin::EnsureScene()
{
  auto currentScene = ignition::rendering::sceneFromFirstRenderEngine();
  if (!currentScene)
  {
    if (!this->sceneWarned)
    {
      ignwarn << "[FrustumGuiPlugin] Scene is not ready yet." << std::endl;
      this->sceneWarned = true;
    }
    return false;
  }

  this->sceneWarned = false;

  std::lock_guard<std::mutex> lock(this->mutex);
  if (this->scene != currentScene)
  {
    if (this->scene)
    {
      for (auto &[entity, cameraState] : this->cameras)
      {
        (void)entity;
        if (cameraState.visual)
          this->scene->DestroyVisual(cameraState.visual, true);
        cameraState.visual.reset();
        cameraState.material.reset();
        cameraState.edgeVisuals.clear();
        cameraState.renderedGeometryRevision = 0;
        cameraState.renderedColorKey.clear();
        cameraState.markerCreationFailed = false;
      }
      for (auto &visual : this->visualsPendingDestroy)
      {
        if (visual)
          this->scene->DestroyVisual(visual, true);
      }
      this->visualsPendingDestroy.clear();
    }
    this->scene = currentScene;
  }

  return true;
}

bool FrustumGuiPlugin::EnsureRenderObjects(CameraState &_cameraState)
{
  if (!_cameraState.visual)
  {
    if (_cameraState.markerCreationFailed || !this->scene)
      return false;

    const std::string visualName =
        "FrustumGuiPluginVisual_" + std::to_string(_cameraState.entity);
    _cameraState.visual = this->scene->CreateVisual(visualName);
    if (!_cameraState.visual)
    {
      ignerr << "[FrustumGuiPlugin] Failed to create visual for camera ["
             << _cameraState.name << "]." << std::endl;
      _cameraState.markerCreationFailed = true;
      return false;
    }

    _cameraState.material = this->scene->CreateMaterial(
        "FrustumGuiPluginMaterial_" + std::to_string(_cameraState.entity));
    if (!_cameraState.material)
    {
      ignerr << "[FrustumGuiPlugin] Failed to create material for camera ["
             << _cameraState.name << "]." << std::endl;
      this->scene->DestroyVisual(_cameraState.visual, true);
      _cameraState.visual.reset();
      _cameraState.markerCreationFailed = true;
      return false;
    }

    _cameraState.material->SetLightingEnabled(false);
    _cameraState.material->SetCastShadows(false);
    _cameraState.material->SetReceiveShadows(false);
    this->scene->RootVisual()->AddChild(_cameraState.visual);
  }

  return _cameraState.visual != nullptr && _cameraState.material != nullptr;
}

void FrustumGuiPlugin::UpdateEdgeVisuals(CameraState &_cameraState)
{
  if (!_cameraState.visual || !_cameraState.material || !this->scene)
    return;

  const auto points = BuildFrustumLineList(_cameraState.snapshot.geometry);
  if (points.empty() || points.size() % 2 != 0u)
  {
    ignerr << "[FrustumGuiPlugin] Frustum geometry build failed for camera ["
           << _cameraState.name << "]." << std::endl;
    return;
  }

  const auto color = _cameraState.snapshot.color;
  _cameraState.material->SetAmbient(color);
  _cameraState.material->SetDiffuse(color);
  _cameraState.material->SetEmissive(color);
  _cameraState.material->SetTransparency(1.0 - color.A());

  const std::size_t edgeCount = points.size() / 2u;
  while (_cameraState.edgeVisuals.size() < edgeCount)
  {
    const auto edgeIndex = _cameraState.edgeVisuals.size();
    auto edgeVisual = this->scene->CreateVisual(
        "FrustumGuiPluginEdge_" + std::to_string(_cameraState.entity) +
        "_" + std::to_string(edgeIndex));
    if (!edgeVisual)
    {
      ignerr << "[FrustumGuiPlugin] Failed to create edge visual for camera ["
             << _cameraState.name << "]." << std::endl;
      return;
    }

    auto cylinder = this->scene->CreateCylinder();
    if (!cylinder)
    {
      ignerr << "[FrustumGuiPlugin] Failed to create cylinder for camera ["
             << _cameraState.name << "]." << std::endl;
      this->scene->DestroyVisual(edgeVisual, true);
      return;
    }

    edgeVisual->AddGeometry(cylinder);
    edgeVisual->SetMaterial(_cameraState.material, false);
    _cameraState.visual->AddChild(edgeVisual);
    _cameraState.edgeVisuals.push_back(edgeVisual);
  }

  for (std::size_t i = edgeCount; i < _cameraState.edgeVisuals.size(); ++i)
    _cameraState.edgeVisuals[i]->SetVisible(false);

  const auto diameter = CylinderDiameter(_cameraState.snapshot.lineWidth);
  for (std::size_t i = 0; i < edgeCount; ++i)
  {
    auto &edgeVisual = _cameraState.edgeVisuals[i];
    const auto &start = points[i * 2u];
    const auto &end = points[i * 2u + 1u];
    const auto length = (end - start).Length();

    edgeVisual->SetLocalPose(EdgePose(start, end));
    edgeVisual->SetLocalScale(diameter, diameter, length);
    edgeVisual->SetVisible(length > 0.0);
  }

  _cameraState.renderedGeometryRevision =
      _cameraState.snapshot.geometryRevision;
  _cameraState.renderedColorKey = ColorKey(color);
  _cameraState.renderedLineWidth = _cameraState.snapshot.lineWidth;
}

bool FrustumGuiPlugin::UpdateSnapshotFromEntity(
    ignition::gazebo::Entity _entity,
    const ignition::gazebo::EntityComponentManager &_ecm)
{
  using namespace ignition::gazebo::components;

  const auto *camera = _ecm.Component<Camera>(_entity);
  const auto *rgbdCamera = _ecm.Component<RgbdCamera>(_entity);
  auto iter = this->cameras.find(_entity);
  if (iter == this->cameras.end())
    return false;

  auto &cameraState = iter->second;

  if (!camera && !rgbdCamera)
  {
    cameraState.snapshot.valid = false;
    return false;
  }

  const auto pose = ignition::gazebo::worldPose(_entity, _ecm);
  const auto *name = _ecm.Component<Name>(_entity);

  Snapshot newSnapshot;
  newSnapshot.valid = true;
  newSnapshot.visible = cameraState.checked;
  newSnapshot.color = cameraState.snapshot.color;
  if (newSnapshot.color == gz::math::Color(1.0f, 0.0f, 0.0f, 0.8f) &&
      cameraState.snapshot.geometryRevision == 0)
  {
    newSnapshot.color = this->config.color;
  }
  newSnapshot.lineWidth = cameraState.snapshot.lineWidth > 0.0
      ? cameraState.snapshot.lineWidth : 10.0;
  newSnapshot.geometry = this->config.geometry;
  newSnapshot.resolvedName = name ? name->Data() : std::to_string(_entity);
  gz::math::Pose3d cameraPose = gz::math::Pose3d::Zero;

  const auto &sensor = camera ? camera->Data() : rgbdCamera->Data();
  if (const auto *cameraSdf = sensor.CameraSensor())
  {
    cameraPose = cameraSdf->RawPose();

    if (!this->config.hasNearClip)
      newSnapshot.geometry.nearClip = cameraSdf->NearClip();
    if (!this->config.hasFarClip)
      newSnapshot.geometry.farClip = cameraSdf->FarClip();
    if (!this->config.hasAspectRatio && cameraSdf->ImageHeight() != 0u)
    {
      newSnapshot.geometry.aspectRatio =
          static_cast<double>(cameraSdf->ImageWidth()) /
          static_cast<double>(cameraSdf->ImageHeight());
    }
    if (!this->config.hasFov)
    {
      newSnapshot.geometry.fov = cameraSdf->HorizontalFov().Radian();
      newSnapshot.geometry.fovSource = FovSource::kHorizontal;
    }
  }

  std::string error;
  if (!ValidateFrustumParameters(newSnapshot.geometry, &error))
  {
    ignerr << "[FrustumGuiPlugin] Invalid parameters for entity [" << _entity
           << "]: " << error << std::endl;
    cameraState.snapshot.valid = false;
    return true;
  }

  newSnapshot.worldPose = pose * cameraPose * this->ConventionPoseOffset()
                        * this->config.poseOffset;

  const bool geometryChanged =
      cameraState.snapshot.geometry.nearClip != newSnapshot.geometry.nearClip ||
      cameraState.snapshot.geometry.farClip != newSnapshot.geometry.farClip ||
      cameraState.snapshot.geometry.fov != newSnapshot.geometry.fov ||
      cameraState.snapshot.geometry.aspectRatio !=
          newSnapshot.geometry.aspectRatio ||
      cameraState.snapshot.geometry.fovSource !=
          newSnapshot.geometry.fovSource ||
      cameraState.snapshot.color != newSnapshot.color;

  newSnapshot.geometryRevision = geometryChanged
      ? cameraState.snapshot.geometryRevision + 1
      : cameraState.snapshot.geometryRevision;
  if (newSnapshot.geometryRevision == 0)
    newSnapshot.geometryRevision = 1;

  cameraState.snapshot = newSnapshot;
  return true;
}

void FrustumGuiPlugin::RefreshCameraStates(
    const ignition::gazebo::EntityComponentManager &_ecm)
{
  using namespace ignition::gazebo::components;

  bool listChanged = false;
  std::size_t cameraCount = 0;
  std::size_t rgbdCameraCount = 0;
  std::unordered_set<ignition::gazebo::Entity> seenEntities;

  {
    std::lock_guard<std::mutex> lock(this->mutex);

    _ecm.Each<Camera>(
        [&](const ignition::gazebo::Entity &_entity,
            const Camera *_camera) -> bool
        {
          ++cameraCount;
          seenEntities.insert(_entity);

          const auto *name = _ecm.Component<Name>(_entity);
          const auto *topic = _ecm.Component<SensorTopic>(_entity);
          const std::string nextName =
              name ? name->Data() :
              (!_camera->Data().Name().empty()
                  ? _camera->Data().Name()
                  : std::to_string(_entity));
          const std::string nextTopic =
              topic ? topic->Data() : _camera->Data().Topic();

          auto iter = this->cameras.find(_entity);
          if (iter == this->cameras.end())
          {
            CameraState state;
            state.entity = _entity;
            state.name = nextName;
            state.topic = nextTopic;
            state.checked = this->InitialCheckedState(
                _entity, state.name, state.topic, _camera->Data());
            state.snapshot.visible = state.checked;
            this->cameras.emplace(_entity, std::move(state));
            listChanged = true;
          }
          else
          {
            if (iter->second.name != nextName || iter->second.topic != nextTopic)
            {
              iter->second.name = nextName;
              iter->second.topic = nextTopic;
              listChanged = true;
            }
          }

          return true;
        });

    _ecm.Each<RgbdCamera>(
        [&](const ignition::gazebo::Entity &_entity,
            const RgbdCamera *_camera) -> bool
        {
          ++rgbdCameraCount;
          seenEntities.insert(_entity);

          const auto *name = _ecm.Component<Name>(_entity);
          const auto *topic = _ecm.Component<SensorTopic>(_entity);
          const std::string nextName =
              name ? name->Data() :
              (!_camera->Data().Name().empty()
                  ? _camera->Data().Name()
                  : std::to_string(_entity));
          const std::string nextTopic =
              topic ? topic->Data() : _camera->Data().Topic();

          auto iter = this->cameras.find(_entity);
          if (iter == this->cameras.end())
          {
            CameraState state;
            state.entity = _entity;
            state.name = nextName;
            state.topic = nextTopic;
            state.checked = this->InitialCheckedState(
                _entity, state.name, state.topic, _camera->Data());
            state.snapshot.visible = state.checked;
            this->cameras.emplace(_entity, std::move(state));
            listChanged = true;
          }
          else
          {
            if (iter->second.name != nextName || iter->second.topic != nextTopic)
            {
              iter->second.name = nextName;
              iter->second.topic = nextTopic;
              listChanged = true;
            }
          }

          return true;
        });

    for (auto iter = this->cameras.begin(); iter != this->cameras.end();)
    {
      if (seenEntities.find(iter->first) != seenEntities.end())
      {
        ++iter;
        continue;
      }

      if (iter->second.visual)
        this->DestroyVisualLater(iter->second.visual);
      iter = this->cameras.erase(iter);
      listChanged = true;
    }

    for (auto &[entity, cameraState] : this->cameras)
    {
      (void)entity;
      this->UpdateSnapshotFromEntity(cameraState.entity, _ecm);
    }

    const std::size_t trackedCount = this->cameras.size();
    if (trackedCount == 0u && (cameraCount > 0u || rgbdCameraCount > 0u))
    {
      ignwarn << "[FrustumGuiPlugin] Camera entities exist in ECM, but none "
              << "were retained in the plugin state." << std::endl;
    }
  }

  if (listChanged)
    this->QueueCameraListRefresh();
}

QVariantList FrustumGuiPlugin::BuildCameraListLocked() const
{
  struct UiCamera
  {
    ignition::gazebo::Entity entity;
    std::string name;
    std::string topic;
    bool checked;
    QString color;
    double lineWidth;
    double hfov;
    double vfov;
    double aspectRatio;
    double nearClip;
    double farClip;
  };

  std::vector<UiCamera> ordered;
  ordered.reserve(this->cameras.size());
  for (const auto &[entity, cameraState] : this->cameras)
  {
    const auto &geometry = cameraState.snapshot.geometry;
    ordered.push_back(
        {
          entity,
          cameraState.name,
          cameraState.topic,
          cameraState.checked,
          ColorHex(cameraState.snapshot.color),
          cameraState.snapshot.lineWidth,
          RadiansToDegrees(HorizontalFov(geometry)),
          RadiansToDegrees(VerticalFov(geometry)),
          geometry.aspectRatio,
          geometry.nearClip,
          geometry.farClip
        });
  }

  std::sort(ordered.begin(), ordered.end(),
      [](const UiCamera &_a, const UiCamera &_b)
      {
        if (_a.name != _b.name)
          return _a.name < _b.name;
        return _a.entity < _b.entity;
      });

  QVariantList result;
  for (const auto &camera : ordered)
  {
    QVariantMap row;
    row.insert("entity", QVariant::fromValue(
        static_cast<qulonglong>(camera.entity)));
    row.insert("name", QString::fromStdString(camera.name));
    row.insert("topic", QString::fromStdString(camera.topic));
    row.insert("checked", camera.checked);
    row.insert("color", camera.color);
    row.insert("lineWidth", camera.lineWidth);
    row.insert("hfov", camera.hfov);
    row.insert("vfov", camera.vfov);
    row.insert("aspectRatio", camera.aspectRatio);
    row.insert("nearClip", camera.nearClip);
    row.insert("farClip", camera.farClip);
    result.push_back(row);
  }

  return result;
}

void FrustumGuiPlugin::QueueCameraListRefresh()
{
  bool shouldQueue = false;
  {
    std::lock_guard<std::mutex> lock(this->mutex);
    this->pendingCameraList = this->BuildCameraListLocked();
    if (!this->cameraListRefreshQueued)
    {
      this->cameraListRefreshQueued = true;
      shouldQueue = true;
    }
  }

  if (shouldQueue)
  {
    QMetaObject::invokeMethod(
        this, &FrustumGuiPlugin::ApplyPendingCameraList,
        Qt::QueuedConnection);
  }
}

bool FrustumGuiPlugin::InitialCheckedState(
    ignition::gazebo::Entity _entity,
    const std::string &_name,
    const std::string &_topic,
    const sdf::Sensor &_sensor) const
{
  const bool hasFilter =
      !this->config.cameraName.empty() ||
      !this->config.topicName.empty() ||
      !this->config.entityName.empty();

  if (!hasFilter)
    return false;

  const bool cameraNameMatch =
      !this->config.cameraName.empty() &&
      (_name == this->config.cameraName ||
       _sensor.Name() == this->config.cameraName);
  const bool topicMatch =
      !this->config.topicName.empty() &&
      (_topic == this->config.topicName ||
       _sensor.Topic() == this->config.topicName);
  const bool entityMatch =
      !this->config.entityName.empty() &&
      (_name == this->config.entityName ||
       std::to_string(_entity) == this->config.entityName);

  return this->config.visible && (cameraNameMatch || topicMatch || entityMatch);
}

void FrustumGuiPlugin::EnsureQmlContextBinding()
{
  if (this->qmlContextBound)
    return;

  auto *context = this->Context();
  if (!context)
    return;

  context->setContextProperty("FrustumGuiPlugin", this);
  this->qmlContextBound = true;
}

void FrustumGuiPlugin::DestroyVisualLater(ignition::rendering::VisualPtr _visual)
{
  if (_visual)
    this->visualsPendingDestroy.push_back(std::move(_visual));
}

gz::math::Pose3d FrustumGuiPlugin::ConventionPoseOffset() const
{
  if (this->config.frameConvention == FrameConvention::kLink)
  {
    return gz::math::Pose3d(
        0.0, 0.0, 0.0,
        0.0, 3.14159265358979323846 * 0.5, 0.0);
  }

  return gz::math::Pose3d::Zero;
}

std::string FrustumGuiPlugin::Trim(const std::string &_value)
{
  const auto begin = std::find_if_not(
      _value.begin(), _value.end(),
      [](unsigned char _c)
      {
        return std::isspace(_c) != 0;
      });
  const auto end = std::find_if_not(
      _value.rbegin(), _value.rend(),
      [](unsigned char _c)
      {
        return std::isspace(_c) != 0;
      }).base();
  if (begin >= end)
    return "";
  return std::string(begin, end);
}

bool FrustumGuiPlugin::ParseBool(
    const tinyxml2::XMLElement *_parent,
    const char *_name,
    bool _defaultValue)
{
  const auto text = ParseString(_parent, _name);
  if (text.empty())
    return _defaultValue;

  const auto lower = ToLower(text);
  return lower == "1" || lower == "true" || lower == "yes" || lower == "on";
}

double FrustumGuiPlugin::ParseDouble(
    const tinyxml2::XMLElement *_parent,
    const char *_name,
    double _defaultValue,
    bool *_parsed)
{
  if (_parsed)
    *_parsed = false;

  if (!_parent || !_name)
    return _defaultValue;

  const auto *elem = _parent->FirstChildElement(_name);
  if (!elem || !elem->GetText())
    return _defaultValue;

  double value = _defaultValue;
  if (elem->QueryDoubleText(&value) != tinyxml2::XML_SUCCESS)
    return _defaultValue;

  if (_parsed)
    *_parsed = true;
  return value;
}

std::string FrustumGuiPlugin::ParseString(
    const tinyxml2::XMLElement *_parent,
    const char *_name,
    const std::string &_defaultValue)
{
  if (!_parent || !_name)
    return _defaultValue;

  const auto *elem = _parent->FirstChildElement(_name);
  if (!elem || !elem->GetText())
    return _defaultValue;

  return Trim(elem->GetText());
}

bool FrustumGuiPlugin::ParseColor(
    const std::string &_text,
    gz::math::Color &_color)
{
  std::istringstream stream(_text);
  double r = 0.0;
  double g = 0.0;
  double b = 0.0;
  if (!(stream >> r >> g >> b))
    return false;

  _color.R(static_cast<float>(r));
  _color.G(static_cast<float>(g));
  _color.B(static_cast<float>(b));
  return true;
}

bool FrustumGuiPlugin::ParsePose(
    const std::string &_text,
    gz::math::Pose3d &_pose)
{
  std::istringstream stream(_text);
  std::array<double, 6> values{};
  for (double &value : values)
  {
    if (!(stream >> value))
      return false;
  }

  _pose = gz::math::Pose3d(
      values[0], values[1], values[2],
      values[3], values[4], values[5]);
  return true;
}
}  // namespace frustum_gui_plugin

IGNITION_ADD_PLUGIN(
    frustum_gui_plugin::FrustumGuiPlugin,
    ignition::gazebo::GuiSystem,
    gz::gui::Plugin)

IGNITION_ADD_PLUGIN_ALIAS(
    frustum_gui_plugin::FrustumGuiPlugin,
    "Camera FOV Frustum",
    "frustum_gui_plugin::FrustumGuiPlugin",
    "frustum_gui_plugin")
