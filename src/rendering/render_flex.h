/*
 * Neo Nexus — CSS Flexible Box Layout Engine (W3C CSS Flexbox Level 1)
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#ifndef RENDER_FLEX_H
#define RENDER_FLEX_H

#include "render_block.h"

namespace khtml
{

class RenderFlex : public RenderBlock
{
public:
    explicit RenderFlex(DOM::NodeImpl *node);
    virtual ~RenderFlex();

    const char *renderName() const override
    {
        return "RenderFlex";
    }
    bool isRenderFlex() const override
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
    void layoutFlexItems(bool relayoutChildren);
};

} // namespace khtml

#endif // RENDER_FLEX_H
