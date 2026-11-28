#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace orbit {
struct AssetVertex { double x{}, y{}, z{}; };
struct AssetTriangle { std::uint32_t a{}, b{}, c{}; };
struct MeshAsset {
    std::string name{"asset"};
    std::vector<AssetVertex> vertices;
    std::vector<AssetTriangle> triangles;
    int red{200}, green{200}, blue{200};
};
struct AssetInstance {
    std::int64_t asset{};
    double x{}, y{}, z{};
    double rx{}, ry{}, rz{};
    double sx{1}, sy{1}, sz{1};
    bool visible{true};
};

class AssetEngine {
public:
    std::int64_t create();
    std::int64_t clone(std::int64_t asset, std::string& error);
    bool clear(std::int64_t asset, std::string& error);
    bool setVertex(std::int64_t asset, std::int64_t index, double x, double y, double z, std::string& error);
    std::int64_t load(const std::string& path, std::string& error);
    bool save(std::int64_t asset, const std::string& path, std::string& error) const;
    bool validate(const std::string& path, std::string& error) const;
    bool addVertex(std::int64_t asset, double x, double y, double z, std::string& error);
    bool addTriangle(std::int64_t asset, std::int64_t a, std::int64_t b, std::int64_t c, std::string& error);
    bool setColor(std::int64_t asset, int r, int g, int b, std::string& error);
    bool setName(std::int64_t asset, const std::string& name, std::string& error);
    std::int64_t spawn(std::int64_t asset, double x, double y, double z, std::string& error);
    bool setPosition(std::int64_t instance, double x, double y, double z, std::string& error);
    bool setRotation(std::int64_t instance, double x, double y, double z, std::string& error);
    bool setScale(std::int64_t instance, double x, double y, double z, std::string& error);
    bool setVisible(std::int64_t instance, bool visible, std::string& error);
    bool remove(std::int64_t instance, std::string& error);
    bool unload(std::int64_t asset, std::string& error);
    const MeshAsset* getAsset(std::int64_t id) const;
    const AssetInstance* getInstance(std::int64_t id) const;
    std::size_t vertexCount(std::int64_t asset) const;
    std::size_t triangleCount(std::int64_t asset) const;
    std::size_t assetCount() const { return assets_.size(); }
    std::size_t instanceCount() const { return instances_.size(); }
    std::size_t totalVertexCount() const;
    std::size_t totalTriangleCount() const;
    std::size_t estimatedMemoryBytes() const;
private:
    std::unordered_map<std::int64_t, MeshAsset> assets_;
    std::unordered_map<std::int64_t, AssetInstance> instances_;
    std::int64_t nextAsset_{1}, nextInstance_{1};
};
}
