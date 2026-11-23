#pragma once

#include "ui/overlays/OverlayBase.h"

namespace nonetgrid {

class RulesOverlay : public OverlayBase
{
    Q_OBJECT

public:
    explicit RulesOverlay(QWidget *parent = nullptr);
};

}  // namespace nonetgrid
