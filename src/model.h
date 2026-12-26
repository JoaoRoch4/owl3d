// SPDX-License-Identifier: BSD-3-Clause

#ifndef MODEL_H
#define MODEL_H

#include <owl/math/vec.h>
#include <owl/model/model.h>
#include <owl/model/solid.h>

#include <QVector3D>

namespace owl3d {

/** A model and what the confetti lands on are owl-stl's, which has no Qt. */
using owl::model::Model;
using owl::model::Solid;

[[nodiscard]] inline owl::math::vec3 vecOf(QVector3D v) {
  return {v.x(), v.y(), v.z()};
}
[[nodiscard]] inline QVector3D qtOf(owl::math::vec3 v) {
  return {v.x, v.y, v.z};
}

}  // namespace owl3d

#endif  // MODEL_H
