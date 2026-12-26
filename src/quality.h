// SPDX-License-Identifier: BSD-3-Clause

#ifndef QUALITY_H
#define QUALITY_H

#include <qqmlregistration.h>

#include <QObject>
#include <QStringList>
#include <cstdint>

class QJSEngine;
class QQmlEngine;

namespace owl3d {

/**
 * How the scene is drawn, as Settings, Graphics lets the user choose (the
 * user, 2026-12-26: "adiciona um combo de resolução da sombra e ao", "um
 * toggle para desligar as partículas", "um combo box de anti-aliasing").
 * CubeView follows it as it changes. Like StyleSettings, it keeps nothing on
 * disk: KeptLooks does.
 *
 * Each combo has its names and which of them is chosen; what they stand for
 * (a side in texels, samples a pixel) is for C++. One for the whole app, on
 * the GUI thread.
 */
class Quality : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  /** The confetti and its shadows. */
  Q_PROPERTY(
      bool particles READ particles WRITE setParticles NOTIFY changed FINAL)
  Q_PROPERTY(QStringList shadowNames READ shadowNames CONSTANT FINAL)
  Q_PROPERTY(int shadow READ shadow WRITE setShadow NOTIFY changed FINAL)
  Q_PROPERTY(QStringList occlusionNames READ occlusionNames CONSTANT FINAL)
  Q_PROPERTY(
      int occlusion READ occlusion WRITE setOcclusion NOTIFY changed FINAL)
  /** Only what the GPU has, once that is known. */
  Q_PROPERTY(
      QStringList smoothingNames READ smoothingNames NOTIFY changed FINAL)
  Q_PROPERTY(
      int smoothing READ smoothing WRITE setSmoothing NOTIFY changed FINAL)
  Q_PROPERTY(QStringList resolutionNames READ resolutionNames CONSTANT FINAL)
  Q_PROPERTY(
      int resolution READ resolution WRITE setResolution NOTIFY changed FINAL)

 public:
  static Quality* instance();
  /** The same one for every QML engine, and never the engine's to delete. */
  static Quality* create(QQmlEngine* qml, QJSEngine* js);

  [[nodiscard]] bool particles() const { return particles_; }
  void setParticles(bool particles);

  // The combos: a number that names no choice changes nothing.
  [[nodiscard]] static QStringList shadowNames();
  [[nodiscard]] int shadow() const { return shadow_; }
  void setShadow(int which);
  [[nodiscard]] static QStringList occlusionNames();
  [[nodiscard]] int occlusion() const { return occlusion_; }
  void setOcclusion(int which);
  [[nodiscard]] QStringList smoothingNames() const;
  [[nodiscard]] int smoothing() const;
  void setSmoothing(int which);
  [[nodiscard]] static QStringList resolutionNames();
  [[nodiscard]] int resolution() const { return resolution_; }
  void setResolution(int which);

  // What they stand for, which is also what is kept on the disk: one that
  // isn't among the choices changes nothing.
  /** The side of the picture the sun sees, in texels; 0: no shadows. */
  [[nodiscard]] std::uint32_t shadowSide() const;
  void setShadowSide(std::uint32_t side);
  /** The ambient occlusion no finer than so many texels a side; 0: none. */
  [[nodiscard]] std::uint32_t occlusionSide() const;
  void setOcclusionSide(std::uint32_t side);
  /** A pixel's samples, as chosen: the GPU may have less. 1: no
   * anti-aliasing. */
  [[nodiscard]] std::uint32_t samples() const;
  void setSamples(std::uint32_t samples);

  /** Of the screen's pixels, along each side, so many in a hundred are drawn;
   * 0: as many as come in time. */
  [[nodiscard]] std::uint32_t percent() const;
  void setPercent(std::uint32_t percent);
  /** The same of 1. */
  [[nodiscard]] float share() const {
    return static_cast<float>(percent()) / 100;
  }

  /** The most samples the GPU has: no more are offered. */
  void setMostSamples(std::uint32_t most);

 signals:
  void changed();

 private:
  Quality();

  /** which in place of kept, and says so. */
  void choose(int& kept, int which, qsizetype choices);

  bool particles_ = true;
  int shadow_;
  int occlusion_;
  int smoothing_;
  int resolution_ = 0;
  std::uint32_t most_samples_;
};

}  // namespace owl3d

#endif  // QUALITY_H
