// C++ 高亮验收样例
#include <QString>
#include <vector>

class Demo {
public:
    explicit Demo(int value) : m_value(value) {}
    int value() const { return m_value; }
private:
    int m_value = 0;
};

int main() {
    const QString text = QStringLiteral("中文");
    std::vector<int> numbers{1, 2, 3};
    return text.isEmpty() ? 1 : 0;
}
