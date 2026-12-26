// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUBEVIEW_H
#define CUBEVIEW_H

#include <qqmlregistration.h>

#include <QQuickItem>
#include <QString>
#include <QStringList>
#include <QThreadPool>
#include <QUrl>
#include <QtTypes>
#include <memory>

#include "cubeworld.h"
#include "scenefile.h"
#include "shape.h"

namespace owl3d {

struct Environment;

/**
 * The demo's picture: CubeWorld, drawn with OpenGL ES (owl::gl) among the
 * scene graph's own commands, in the light of a place: its HDRI, by day or by
 * night. The place is read on a thread of the pool, so it comes a moment after
 * the window; so is a model once it is chosen, and what was there stays until
 * then. Scene.qml passes the fingers and the time on.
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
  /** The place was read, and the cube is there in its light. */
  Q_PROPERTY(bool ready READ ready NOTIFY readyChanged FINAL)
  /** Which place: at first, the one the hour asks for. */
  Q_PROPERTY(bool night READ night WRITE setNight NOTIFY nightChanged FINAL)
  /** What can be under the confetti, by its name: a shape, of glass or of one
   * of the materials, or a model. The last is the user's file, once open()ed.
   */
  Q_PROPERTY(QStringList looks READ allLooks NOTIFY openedChanged FINAL)
  /** Which of looks is; at first the glass (the user, 2026-12-25). */
  Q_PROPERTY(int look READ look WRITE setLook NOTIFY lookChanged FINAL)
  /** The shapes a material or the glass can have, by their names. */
  Q_PROPERTY(QStringList shapes READ shapes CONSTANT FINAL)
  /** Which of shapes is; at first the cube. */
  Q_PROPERTY(int shape READ shape WRITE setShape NOTIFY shapeChanged FINAL)
  /** Whether what is looked at has the shape: a model has its own. */
  Q_PROPERTY(bool shaped READ shaped NOTIFY lookChanged FINAL)
  /** A file is being read. */
  Q_PROPERTY(bool opening READ opening NOTIFY openedChanged FINAL)
  /** What there is to say of the last one: why it can't be opened, or what of
   * it isn't there. Often nothing. */
  Q_PROPERTY(QString notice READ notice NOTIFY openedChanged FINAL)
  /** The GPU and its OpenGL ES, once it drew. */
  Q_PROPERTY(QString driver READ driver NOTIFY driverChanged FINAL)

 public:
  explicit CubeView(QQuickItem* parent = nullptr);

  bool drawn() const { return drawn_; }
  bool ready() const { return place_ != nullptr; }
  bool night() const { return night_; }
  void setNight(bool night);
  /** The app's own. */
  static QStringList looks();
  QStringList allLooks() const;
  int look() const { return look_; }
  void setLook(int look);
  static QStringList shapes();
  int shape() const { return shape_; }
  void setShape(int shape);
  bool shaped() const;
  /** What is drawn is what was asked for: a model takes a moment to read, and
   * a shape to make. */
  [[nodiscard]] bool settled() const;
  bool opening() const { return opening_; }
  QString notice() const { return notice_; }
  QString driver() const { return driver_; }
  /** Whether it is dark at that hour of the day. */
  static bool darkAt(int hour) { return hour < 6 || hour >= 18; }
  const CubeWorld& world() const { return world_; }

  /** Looks at the user's own file (openFile()), once it is read. */
  Q_INVOKABLE void open(const QUrl& file);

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
  void shapeChanged();
  void openedChanged();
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
  /** What is drawn: look_ and shape_, or the ones before while their model is
   * read or made. */
  struct Shown {
    int look = 0;
    Shape shape = Shape::kCube;
    Body body{}; /**< Nothing for the cube. */
  };
  /** Brings what look_ and shape_ ask for, off this thread if it takes long. */
  void bring();
  /** Draws it, and the confetti lands on it. */
  void show(Shown shown);
  void opened(const OpenedResult& read);
  void refuse(const char* why);

  CubeWorld world_;
  std::shared_ptr<const Environment> place_;
  bool night_;
  int look_ = 0;
  int shape_ = 0;
  Shown shown_;
  Opened opened_; /**< With no name: none yet. */
  bool opening_ = false;
  QString notice_;
  QString driver_;
  bool drawn_ = false;
  bool refused_ = false;
  /** Last: it waits for the reading before the rest goes. */
  QThreadPool pool_;
};

}  // namespace owl3d

#endif  // CUBEVIEW_H
