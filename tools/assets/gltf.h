// SPDX-License-Identifier: BSD-3-Clause

#ifndef GLTF_H
#define GLTF_H

#include <QByteArray>
#include <QString>
#include <QVector2D>
#include <QVector3D>
#include <cstdint>
#include <expected>
#include <vector>

/** What a surface is: its pictures, as the files hold them. */
struct Material {
  QByteArray color;
  QByteArray normal;
  QByteArray rough_metal; /**< Green and blue, as glTF has them. */
  float rough = 1;        /**< Times the picture's. */
  float metal = 1;
};

/** A model read from a glTF, a triangle after another; y up. */
struct Mesh {
  struct Corner {
    QVector3D at;
    QVector3D normal;
    QVector3D tangent;
    float side = 1; /**< The bitangent: cross(normal, tangent) times this. */
    QVector2D uv;   /**< (0, 0) is the pictures' top left. */
  };
  std::vector<Corner> corners;
  std::vector<std::uint32_t> opaque;      /**< Three corners a triangle. */
  std::vector<std::uint32_t> see_through; /**< The same, of alphaMode BLEND. */

  Material material;            /**< The opaque triangles'. */
  QByteArray see_through_color; /**< Its alpha is how opaque that is. */
};

/**
 * The one mesh of a glTF as Blender writes it (.gltf and .bin apart), with
 * normals, tangents and one picture for each thing. What it lacks is the
 * error.
 */
std::expected<Mesh, QString> readMesh(const QString& path);

/** The first material of a glTF, whatever wears it. */
std::expected<Material, QString> readMaterial(const QString& path);

#endif  // GLTF_H
