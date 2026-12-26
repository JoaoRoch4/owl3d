// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUBEVIEW_H
#define CUBEVIEW_H

#include <qqmlregistration.h>

#include <QQuickItem>
#include <QString>
#include <QStringList>
#include <QThreadPool>
#include <QtTypes>
#include <memory>

#include "cubeworld.h"

namespace owl3d {

struct Environment;
struct Model;

/**
 * The demo's picture: CubeWorld, drawn with OpenGL ES (owl::gl) among the
 * scene graph's own commands, in the light of a place: its HDRI, by day or by
 * night. The place and the model are read on a thread of the pool, so all of
 * it comes a moment after the window. Scene.qml passes the fingers and the
 * time on.
 *
 * Nothing moves by itself: advance() does it, once a frame. Never put it in
 * an item with a layer: it would come out upside down there.
 */
class CubeView : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  /** False where GLES can't draw it: a window of another API, or a driver
   * that refused the shaders. */
  Q_PROPERTY(bool drawn READ drawn NOTIFY drawnChanged FINAL)
  /** The place and the model were read, and the cube is there with them. */
  Q_PROPERTY(bool ready READ ready NOTIFY readyChanged FINAL)
  /** Which place: at first, the one the hour asks for. */
  Q_PROPERTY(bool night READ night WRITE setNight NOTIFY nightChanged FINAL)
  /** What can be under the confetti, by its name: the cube, of glass or of
   * one of the materials, or a model. */
  Q_PROPERTY(QStringList looks READ looks CONSTANT FINAL)
  /** Which of looks is; at first the glass (the user, 2026-12-25). */
  Q_PROPERTY(int look READ look WRITE setLook NOTIFY lookChanged FINAL)
  /** The GPU and its OpenGL ES, once it drew. */
  Q_PROPERTY(QString driver READ driver NOTIFY driverChanged FINAL)

 public:
  explicit CubeView(QQuickItem* parent = nullptr);

  bool drawn() const { return drawn_; }
  bool ready() const { return model_ != nullptr && place_ != nullptr; }
  bool night() const { return night_; }
  void setNight(bool night);
  static QStringList looks();
  int look() const { return look_; }
  void setLook(int look);
  QString driver() const { return driver_; }
  /** Whether it is dark at that hour of the day. */
  static bool darkAt(int hour) { return hour < 6 || hour >= 18; }
  const CubeWorld& world() const { return world_; }

  /** seconds went by. */
  Q_INVOKABLE void advance(qreal seconds);
  /** A finger down, and the last one up. */
  Q_INVOKABLE void grab();
  Q_INVOKABLE void letGo();
  /** The finger moved by (x, y) dp. */
  Q_INVOKABLE void turnBy(qreal x, qreal y);
  /** Two fingers: scale times as far apart, turned by degrees. */
  Q_INVOKABLE void pinchBy(qreal scale, qreal degrees);

 signals:
  void drawnChanged();
  void readyChanged();
  void nightChanged();
  void lookChanged();
  void driverChanged();

 protected:
  QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData* data) override;
  void itemChange(ItemChange change, const ItemChangeData& value) override;
  void geometryChange(const QRectF& now, const QRectF& before) override;

 private:
  /** Whether the window draws with OpenGL, once that is known. */
  void findOut();
  /** Reads night_'s place, off this thread. */
  void goThere();
  /** What the confetti lands on is what is looked at. */
  void settle();
  void refuse(const char* why);

  CubeWorld world_;
  std::shared_ptr<const Model> model_;
  std::shared_ptr<const Environment> place_;
  bool night_;
  int look_ = 0;
  QString driver_;
  bool drawn_ = false;
  bool refused_ = false;
  /** Last: it waits for the reading before the rest goes. */
  QThreadPool pool_;
};

}  // namespace owl3d

#endif  // CUBEVIEW_H
