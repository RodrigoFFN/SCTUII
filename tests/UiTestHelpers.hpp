#pragma once
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <algorithm>

inline QQuickItem *uiFind(QQuickItem *parent, const QString &name) {
  if (parent->objectName() == name)
    return parent;
  for (auto *child : parent->childItems())
    if (auto *found = uiFind(child, name))
      return found;
  return nullptr;
}
inline void uiScrollTo(QQuickItem *item) {
  if (!item)
    return;
  bool moved = false;
  for (auto *p = item->parentItem(); p; p = p->parentItem()) {
    if (!p->property("contentY").isValid())
      continue;
    auto *content = qvariant_cast<QQuickItem *>(p->property("contentItem"));
    if (!content)
      continue;
    double y = item->mapToItem(content, QPointF(0, 0)).y();
    const double current = p->property("contentY").toDouble();
    if (y < current + 8 || y + item->height() > current + p->height() - 8) {
      moved = true;
      p->setProperty(
          "contentY",
          std::clamp(y - 12., 0.,
                     std::max(0., p->property("contentHeight").toDouble() -
                                      p->height())));
    }
  }
  if (moved)
    QTest::qWait(20);
}
inline bool uiClick(QQuickWindow *window, QQuickItem *item) {
  if (!item || !item->isEnabled() || !item->isVisible())
    return false;
  uiScrollTo(item);
  QTest::mouseClick(
      window, Qt::LeftButton, Qt::NoModifier,
      item->mapToScene(QPointF(item->width() / 2, item->height() / 2))
          .toPoint());
  QTest::qWait(50);
  return true;
}
// Exercise actual disclosure controls before clicking an option; never call its
// handler directly.
inline void prepareUiTarget(QQuickWindow *window, const QString &name) {
  auto find = [&](const QString &n) {
    return uiFind(window->contentItem(), n);
  };
  if (name.startsWith("template_") && (!find(name) || !find(name)->isVisible()))
    uiClick(window, find("templatesButton"));
  QString section;
  if (name == "greenField" || name == "redField" || name == "policyBox")
    section = "signalSection";
  else if (name == "scenarioBox" || name == "simulationMapBox" ||
           name == "variedRoutes")
    section = "scenarioSection";
  else if (name == "countField" || name == "arrivalField" ||
           name == "crossingField")
    section = "demandSection";
  if (!section.isEmpty())
    if (auto *s = find(section); s && !s->property("expanded").toBool())
      uiClick(window, s);
  uiScrollTo(find(name));
}
