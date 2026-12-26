// SPDX-License-Identifier: BSD-3-Clause

#ifndef SCENEFILE_H
#define SCENEFILE_H

#include <owl/math/affine.h>
#include <owl/model/scene.h>

#include <QString>
#include <QStringList>
#include <expected>
#include <memory>
#include <variant>

#include "model.h"

namespace owl3d {

/** A whole scene to look at (the user, 2026-12-26: "já faz o app e a STL
 * entender o que é um arquivo .blend"). */
struct Exhibit {
  owl::model::Scene scene;
  /** From the scene's space to a model's: its middle at 0, and as large. */
  owl::math::affine placed;
  Solid skin; /**< What the confetti lands on, in a model's space. */
};

/** What is drawn with a depth buffer, if anything is: the cube needs none. */
using Body = std::variant<std::monostate, std::shared_ptr<const Model>,
                          std::shared_ptr<const Exhibit>>;

/** A file of the user's. */
struct Opened {
  QString name;
  Body body;
  QStringList lacks; /**< What of it isn't there, each in words. */
};
/** It, or why it can't be, in words. */
using OpenedResult = std::expected<Opened, QString>;

/**
 * Reads a .owl3 (a model or a scene), a .blend, or a .zip with one of them in
 * it, as Poly Haven's are: a .blend's pictures may be beside it there. path is
 * a file's or a resource's, or a content:// address of Android's. Takes seconds
 * and all the cores: not for the GUI's thread.
 */
[[nodiscard]] OpenedResult openFile(const QString& path);

}  // namespace owl3d

#endif  // SCENEFILE_H
