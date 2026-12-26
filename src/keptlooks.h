// SPDX-License-Identifier: BSD-3-Clause

#ifndef KEPTLOOKS_H
#define KEPTLOOKS_H

#include <owl/async/worker.h>

#include <QObject>

namespace owl3d {

/**
 * StyleSettings' and Quality's values from one run of the app to the next: read
 * as it starts, and written after each change on a thread of its own, so the
 * screen never waits for the disk.
 */
class KeptLooks : public QObject {
 public:
  explicit KeptLooks(QObject* parent = nullptr);

 private:
  void save();
  void saveQuality();

  owl::async::Worker writer_;
};

}  // namespace owl3d

#endif  // KEPTLOOKS_H
