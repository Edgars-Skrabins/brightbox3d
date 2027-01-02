#include "Geometry/ModelAsset.h"

#include "Serialization/BinaryStream.h"

#include <algorithm>

namespace DeimosForge::Geometry
{
    namespace
    {
        constexpr uint32_t ModelFormatVersion = 1;
        constexpr int32_t NoIndex = -1;

        bool IsMeshValid(const MeshData& mesh)
        {
            size_t vertices = mesh.vertices.size();
            size_t indices = mesh.indices.size();
            return std::ranges::all_of(mesh.indices, [vertices](uint32_t index) { return index < vertices; })
                && std::ranges::all_of(mesh.subMeshes, [indices](const SubMesh& subMesh) { return subMesh.indexOffset <= indices && subMesh.indexCount <= indices - subMesh.indexOffset; });
        }

        bool IsIndexOrNone(int32_t index, size_t count)
        {
            return index == NoIndex || (index >= 0 && static_cast<size_t>(index) < count);
        }

        bool AreNodesValid(const std::vector<ModelNode>& nodes, size_t meshCount)
        {
            for (size_t i = 0; i < nodes.size(); ++i)
            {
                if (!IsIndexOrNone(nodes[i].parent, i) || !IsIndexOrNone(nodes[i].mesh, meshCount))
                {
                    return false;
                }
            }
            return true;
        }
    }

    std::vector<uint8_t> ModelAsset::Serialize() const
    {
        Serialization::BinaryWriter writer;
        writer.Write(ModelFormatVersion);
        writer.WriteVarUInt(m_meshes.size());
        for (const MeshData& mesh : m_meshes)
        {
            writer.WriteString(mesh.name);
            writer.WriteVector(mesh.vertices);
            writer.WriteVector(mesh.indices);
            writer.WriteVector(mesh.subMeshes);
            writer.Write(mesh.bounds);
        }
        writer.WriteVarUInt(m_nodes.size());
        for (const ModelNode& node : m_nodes)
        {
            writer.WriteString(node.name);
            writer.Write(node.parent);
            writer.Write(node.position);
            writer.Write(node.rotation);
            writer.Write(node.scale);
            writer.Write(node.mesh);
        }
        writer.WriteVarUInt(m_materials.size());
        for (const EmbeddedMaterial& material : m_materials)
        {
            writer.WriteString(material.name);
            writer.Write(material.baseColor);
            writer.Write(material.metallic);
            writer.Write(material.roughness);
            writer.WriteString(material.baseColorTexture);
            writer.WriteString(material.normalTexture);
        }
        return std::move(writer.GetBuffer());
    }

    bool ModelAsset::Deserialize(const uint8_t* data, size_t size)
    {
        Serialization::BinaryReader reader(data, size);
        uint32_t version = 0;
        if (!reader.Read(version) || version != ModelFormatVersion)
        {
            return false;
        }
        reader.ReadList(m_meshes, [&](MeshData& mesh)
        {
            reader.ReadString(mesh.name);
            reader.ReadVector(mesh.vertices);
            reader.ReadVector(mesh.indices);
            reader.ReadVector(mesh.subMeshes);
            reader.Read(mesh.bounds);
        });
        reader.ReadList(m_nodes, [&](ModelNode& node)
        {
            reader.ReadString(node.name);
            reader.Read(node.parent);
            reader.Read(node.position);
            reader.Read(node.rotation);
            reader.Read(node.scale);
            reader.Read(node.mesh);
        });
        reader.ReadList(m_materials, [&](EmbeddedMaterial& material)
        {
            reader.ReadString(material.name);
            reader.Read(material.baseColor);
            reader.Read(material.metallic);
            reader.Read(material.roughness);
            reader.ReadString(material.baseColorTexture);
            reader.ReadString(material.normalTexture);
        });
        return !reader.Failed() && std::ranges::all_of(m_meshes, IsMeshValid) && AreNodesValid(m_nodes, m_meshes.size());
    }
}
