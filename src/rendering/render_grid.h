/*
 * Hooda Browser — Native CSS Grid Layout Engine (W3C CSS Grid Layout Level 1)
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#ifndef RENDER_GRID_H
#define RENDER_GRID_H

#include "render_block.h"

namespace khtml
{

class RenderGrid : public RenderBlock
{
public:
    explicit RenderGrid(DOM::NodeImpl *node);
    virtual ~RenderGrid();

    const char *renderName() const override
    {
        return "RenderGrid";
    }
    bool isRenderGrid() const override
    {
        return true;
    }
    bool isSelfCollapsingBlock() const override
    {
        return false;
    }

    void addChildToFlow(RenderObject *newChild, RenderObject *beforeChild) override;
    void layout() override;
    void layoutBlock(bool relayoutChildren) override;
    void calcMinMaxWidth() override;

private:
    void layoutGridItems(bool relayoutChildren);
};

} // namespace khtml

#endif // RENDER_GRID_H
