#include "experiment/Experiments.h"

#include "experiment/ClipExperiment.h"
#include "experiment/Common.h"
#include "experiment/IndirectExperiment.h"
#include "experiment/ShadowExperiment.h"

#include <filesystem>
#include <fstream>
#include <system_error>
#include <vector>

bool runExperiments(const std::string &assetDirectory,
                    const std::string &outputDirectory, std::string *error)
{
    if (error != nullptr)
    {
        error->clear();
    }
    auto fail = [&](const std::string &message) {
        if (error != nullptr)
        {
            *error = message;
        }
        return false;
    };
    if (outputDirectory.empty())
    {
        return fail("实验输出根目录为空");
    }

    // 先在内存中完成三组实验与全部内部断言；任一失败都不落半成品文件。
    experiment::Artifacts artifacts;
    std::string buildError;
    if (!experiment::buildClipExperimentArtifacts(assetDirectory, artifacts, buildError))
    {
        return fail(buildError.empty() ? "实验1失败" : buildError);
    }
    if (!experiment::buildShadowExperimentArtifacts(assetDirectory, artifacts, buildError))
    {
        return fail(buildError.empty() ? "实验2失败" : buildError);
    }
    if (!experiment::buildIndirectExperimentArtifacts(assetDirectory, artifacts, buildError))
    {
        return fail(buildError.empty() ? "实验3失败" : buildError);
    }

    const std::filesystem::path root(outputDirectory);
    std::error_code ec;
    std::filesystem::create_directories(root, ec);
    if (ec)
    {
        return fail("无法创建实验输出根目录: " + ec.message());
    }

    std::vector<std::filesystem::path> writtenFiles;
    auto failWrite = [&](const std::string &message) {
        // 只清理本轮已经写出的实验文件，绝不删除预先存在的预测/记录/README。
        for (const std::filesystem::path &path : writtenFiles)
        {
            std::error_code removeError;
            std::filesystem::remove(path, removeError);
        }
        return fail(message);
    };
    for (const auto &entry : artifacts)
    {
        const std::filesystem::path target = root / entry.first;
        std::filesystem::create_directories(target.parent_path(), ec);
        if (ec)
        {
            return failWrite("无法创建输出子目录 " + target.parent_path().string() + ": " +
                             ec.message());
        }
        std::ofstream stream(target, std::ios::binary | std::ios::trunc);
        if (!stream)
        {
            return failWrite("无法打开输出文件: " + target.string());
        }
        writtenFiles.push_back(target);
        stream.write(reinterpret_cast<const char *>(entry.second.data()),
                     static_cast<std::streamsize>(entry.second.size()));
        if (!stream)
        {
            stream.close();
            return failWrite("写入输出文件失败: " + target.string());
        }
    }
    return true;
}
