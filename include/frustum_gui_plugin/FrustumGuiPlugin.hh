#ifndef FRUSTUM_GUI_PLUGIN_FRUSTUMGUIPLUGIN_HH_
#define FRUSTUM_GUI_PLUGIN_FRUSTUMGUIPLUGIN_HH_

#include <QObject>
#include <QString>
#include <QVariantList>

#include <map>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

#include <tinyxml2.h>
#include <sdf/Sensor.hh>

#include <gz/sim/gui/GuiSystem.hh>
#include <gz/math/Color.hh>
#include <gz/math/Pose3.hh>
#include <gz/rendering/Material.hh>
#include <gz/rendering/Scene.hh>
#include <gz/rendering/Visual.hh>
#include <gz/sim/Entity.hh>

#include "frustum_gui_plugin/FrustumGeometry.hh"

namespace frustum_gui_plugin
{
class FrustumGuiPlugin : public ignition::gazebo::GuiSystem
{
  Q_OBJECT
  Q_PROPERTY(QVariantList cameraList READ Cameras NOTIFY CamerasChanged)
  Q_PROPERTY(int cameraCount READ CameraCount NOTIFY CamerasChanged)

  public: FrustumGuiPlugin();
  public: ~FrustumGuiPlugin() override;

  public: QVariantList Cameras() const;
  public: int CameraCount() const;
  public: Q_INVOKABLE QVariantMap CameraAt(int _index) const;
  public: Q_INVOKABLE void SetCameraChecked(qulonglong _entity, bool _checked);
  public: Q_INVOKABLE void SetCameraColor(
      qulonglong _entity, const QString &_color);
  public: Q_INVOKABLE void SetCameraLineWidth(
      qulonglong _entity, double _lineWidth);

  protected: void LoadConfig(const tinyxml2::XMLElement *_pluginElem) override;

  public: void Update(const ignition::gazebo::UpdateInfo &_info,
                      ignition::gazebo::EntityComponentManager &_ecm) override;

  public: bool eventFilter(QObject *_obj, QEvent *_event) override;

  signals: void CamerasChanged();

  private slots: void ApplyPendingCameraList();

  private: enum class FrameConvention
  {
    kOptical,
    kLink,
  };

  private: struct Config
  {
    std::string cameraName;
    std::string topicName;
    std::string entityName;
    FrustumParameters geometry;
    gz::math::Color color{1.0f, 0.0f, 0.0f, 0.8f};
    bool visible{true};
    FrameConvention frameConvention{FrameConvention::kOptical};
    gz::math::Pose3d poseOffset{gz::math::Pose3d::Zero};
    bool hasNearClip{false};
    bool hasFarClip{false};
    bool hasAspectRatio{false};
    bool hasFov{false};
  };

  private: struct Snapshot
  {
    bool valid{false};
    bool visible{false};
    gz::math::Pose3d worldPose{gz::math::Pose3d::Zero};
    FrustumParameters geometry;
    gz::math::Color color{1.0f, 0.0f, 0.0f, 0.8f};
    double lineWidth{10.0};
    std::string resolvedName;
    std::size_t geometryRevision{0};
  };

  private: struct CameraState
  {
    ignition::gazebo::Entity entity{ignition::gazebo::kNullEntity};
    std::string name;
    std::string topic;
    bool checked{false};
    Snapshot snapshot;
    ignition::rendering::VisualPtr visual;
    ignition::rendering::MaterialPtr material;
    std::vector<ignition::rendering::VisualPtr> edgeVisuals;
    bool markerCreationFailed{false};
    std::size_t renderedGeometryRevision{0};
    std::string renderedColorKey;
    double renderedLineWidth{10.0};
  };

  private: void InstallEventFilters();
  private: void OnPreRender();
  private: void ResetVisuals();
  private: bool EnsureScene();
  private: bool EnsureRenderObjects(CameraState &_cameraState);
  private: void UpdateEdgeVisuals(CameraState &_cameraState);
  private: bool UpdateSnapshotFromEntity(
      ignition::gazebo::Entity _entity,
      const ignition::gazebo::EntityComponentManager &_ecm);
  private: void RefreshCameraStates(
      const ignition::gazebo::EntityComponentManager &_ecm);
  private: QVariantList BuildCameraListLocked() const;
  private: void QueueCameraListRefresh();
  private: bool InitialCheckedState(
      ignition::gazebo::Entity _entity,
      const std::string &_name,
      const std::string &_topic,
      const sdf::Sensor &_sensor) const;
  private: void EnsureQmlContextBinding();
  private: void DestroyVisualLater(ignition::rendering::VisualPtr _visual);
  private: gz::math::Pose3d ConventionPoseOffset() const;

  private: static std::string Trim(const std::string &_value);
  private: static bool ParseBool(
      const tinyxml2::XMLElement *_parent,
      const char *_name,
      bool _defaultValue);
  private: static double ParseDouble(
      const tinyxml2::XMLElement *_parent,
      const char *_name,
      double _defaultValue,
      bool *_parsed = nullptr);
  private: static std::string ParseString(
      const tinyxml2::XMLElement *_parent,
      const char *_name,
      const std::string &_defaultValue = "");
  private: static bool ParseColor(
      const std::string &_text,
      gz::math::Color &_color);
  private: static bool ParsePose(
      const std::string &_text,
      gz::math::Pose3d &_pose);

  private: Config config;
  private: mutable std::mutex mutex;
  private: std::map<ignition::gazebo::Entity, CameraState> cameras;
  private: std::vector<ignition::rendering::VisualPtr> visualsPendingDestroy;

  private: ignition::rendering::ScenePtr scene;

  private: bool appFilterInstalled{false};
  private: bool windowFilterInstalled{false};
  private: bool sceneWarned{false};
  private: QVariantList cameraList;
  private: QVariantList pendingCameraList;
  private: bool cameraListRefreshQueued{false};
  private: bool qmlContextBound{false};
};
}  // namespace frustum_gui_plugin

#endif
