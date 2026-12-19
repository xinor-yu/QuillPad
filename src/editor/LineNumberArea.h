#pragma once

#include <QWidget>

namespace quillpad {

class EditorWidget;

// 行号栏：仅绘制可见块，宽度按 blockCount 位数 + DPR 计算，150% 缩放下不错位。
class LineNumberArea : public QWidget
{
    Q_OBJECT

public:
    explicit LineNumberArea(EditorWidget *editor);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    EditorWidget *m_editor;
};

} // namespace quillpad
