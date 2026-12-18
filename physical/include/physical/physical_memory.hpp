#pragma once

#include <cstdint>
#include <list>
#include <map>
#include <vector>

namespace physical {

using Size = std::uint64_t; // 统一分配单位为KiB

enum class Mode { Fixed, Variable };
enum class Fit { First, Best };
enum class Result { Success, InvalidRequest, DuplicateProcess, NoSuitablePartition, ProcessNotFound };

//分区结构，包含分区起始地址，大小，进程号和申请内存大小以及判断分区是否空闲方法
struct Partition {
    Size start{};
    Size size{};
    int pid{}; // 0 denotes a free partition
    Size requested{};

    bool isFree() const { return pid == 0; }
};

struct Statistics {
    Size capacity{};
    Size requested{};
    Size occupied{};
    Size free{};
    Size largestFree{};
    Size internalFragmentation{};
    Size externalFragmentation{};
};
//内存类，定义接口
class Memory {
public:
    explicit Memory(Size capacity = 1024);

    void configureFixed(const std::vector<Size>& sizes);//初始化固定分区
    void configureVariable(Size capacity);//初始化可变分区

    Mode mode() const { return mode_; }
    Result allocate(int pid, Size requested, Fit fit = Fit::First);//分配内存
    Result release(int pid);//回收内存

    std::vector<Partition> snapshot() const;//获取分区布局
    Statistics statistics() const;//计算内存统计数据

private:
    struct FreeBlock {
        Size start;
        Size size;
    };

    Mode mode_{Mode::Variable};
    Size capacity_{};
    std::vector<Partition> fixed_;
    std::list<FreeBlock> free_; 
    std::map<int, Partition> allocated_;
    //使用了三种STL用于保存排序分区和根据pid查找分区
};

} 
