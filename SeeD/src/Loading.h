#pragma once

// What is known about every asset: its cache file, where it was imported from, its type, and where
// it lives once loaded (storageIndex). The loaders work with this half only; AssetLibrary, defined
// after them, adds the loading and owns the loaders and the loaded objects.
struct AssetCatalog
{
    std::shared_mutex lock;

    enum class AssetType
    {
        mesh,
        shader,
        texture
    };
    struct Asset
    {
        String path;
        String originalFilePath;
        AssetType type;
        uint storageIndex = ~0u;        // where the loaded object lives in its store; ~0u = not loaded
        uint lastGetFrameCount = 0;
        bool Resident() const { return storageIndex != ~0u; }
    };
    String assetsPath;
    std::unordered_map<assetID, Asset> map;
    std::vector<assetID> assetsAlive;
    String importPath;
    std::unordered_map<assetID, String> allAssetsInImportPath;
    String allAssetsIndexedPath;        // importPath the index above was built from (for diagnostics)

    AssetType GetType(assetID id)
    {
        String path = GetPath(id);
        int extentionStart = (uint)path.find_last_of('.') + 1;
        String extenstion = path.substr(extentionStart);
        AssetType type;
        if (extenstion.starts_with("mesh")) type = AssetType::mesh;
        else if (extenstion.starts_with("hlsl")) type = AssetType::shader;
        else if (extenstion.starts_with("tex")) type = AssetType::texture;

        return type;
    }

    assetID Add(String path, String originalFilePath, assetID id = {})
    {
        ZoneScoped;
        if(id.hash == 0)
            id.hash = std::hash<std::string>{}(path);
        lock.lock();
        map[id].path = path;
        map[id].originalFilePath = originalFilePath;
        map[id].type = GetType(id);
        lock.unlock();
        return id;
    }

    // Per-frame safe Add: once the id is known it builds no String and only takes the shared lock.
    // std::hash<string_view> matches std::hash<string>, so the id is the one Add would compute.
    assetID AddIfMissing(const char* path, assetID id = {})
    {
        if (id.hash == 0)
            id.hash = std::hash<std::string_view>{}(path);
        bool known;
        {
            std::shared_lock<std::shared_mutex> lk(lock);
            known = map.contains(id);
        }
        if (!known)
            Add(path, path, id);
        return id;
    }

    // The cache file behind `id` was rewritten (re-import): forget the resident copy so the next
    // Get() streams the new file in. Meshes only (MeshLoader::Write): the old MeshStorage slot is
    // leaked (no slot reclaim yet, and in-flight frames may still read it) -- acceptable for an
    // editor re-import.
    void DropResident(assetID id)
    {
        std::unique_lock<std::shared_mutex> lk(lock);
        auto it = map.find(id);
        if (it == map.end() || !it->second.Resident())
            return;
        seedAssert(it->second.type == AssetType::mesh);
        it->second.storageIndex = ~0u;
        it->second.lastGetFrameCount = 0;
        assetsAlive.erase(std::remove(assetsAlive.begin(), assetsAlive.end(), id), assetsAlive.end());
    }

    assetID AddHardCoded(String path)
    {
        ZoneScoped;
        return Add(path, path);
    }

    String GetPath(assetID id)
    {
        seedAssert(map.contains(id));
        return map[id].path;
    }

    bool ProbeCache(assetID id)
    {
        String base = std::format("{}{}", assetsPath.c_str(), id.hash);
        String path;
        AssetType type;
        if (std::filesystem::exists((std::string)(base + ".mesh"))) { path = base + ".mesh"; type = AssetType::mesh; }
        else if (std::filesystem::exists((std::string)(base + ".tex"))) { path = base + ".tex"; type = AssetType::texture; }
        else return false;

        lock.lock();
        map[id].path = path;
        map[id].type = type;
        map[id].originalFilePath = "";
        map[id].storageIndex = ~0u;
        lock.unlock();
        return true;
    }

    String FindInImportPath(String name)
    {
        ZoneScoped;
#ifdef SEED_DEPLOY
        return ""; // a deployed game has no import sources, only the Cache
#endif
        size_t last = name.find_last_of("\\");
        if (last != -1)
            name = name.substr(last + 1);
        last = name.find_last_of("/");
        if (last != -1)
            name = name.substr(last + 1);
        name = name.ToLower();


        if (allAssetsInImportPath.size() == 0)
        {
            std::error_code ec;
            for (const auto& p : std::filesystem::recursive_directory_iterator((std::string)importPath,
                     std::filesystem::directory_options::skip_permission_denied, ec))
            {
                if (!std::filesystem::is_directory(p))
                {
                    String pName = p.path().filename().string();
                    assetID id;
                    id.hash = std::hash<std::string>{}(pName.ToLower());
                    allAssetsInImportPath[id] = p.path().string();
                }
            }
            allAssetsIndexedPath = importPath;
            if (ec)
                IOs::Log("AssetLibrary: cannot scan import path '{}': {}", importPath.c_str(), ec.message());
            IOs::Log("AssetLibrary: indexed {} file(s) under import path '{}' (index is built once per session: "
                     "files added later are not seen until restart)", allAssetsInImportPath.size(), importPath.c_str());
            //return "";
        }
        //else
        {
            assetID id;
            id.hash = std::hash<std::string>{}(name);

            if (allAssetsInImportPath.contains(id))
                return allAssetsInImportPath[id];
        }
        if (allAssetsIndexedPath != importPath)
            IOs::Log("AssetLibrary: import path changed to '{}' but the file index was built from '{}'",
                     importPath.c_str(), allAssetsIndexedPath.c_str());
        return "";
    }
};

//#include "../../Third/DirectXTex-main/WICTextureLoader/WICTextureLoader12.h"
//#include "../../Third/DirectXTex-main/DDSTextureLoader/DDSTextureLoader12.h"

// "0x80070002 (The system cannot find the file specified.)" for logs
inline std::string HResultText(HRESULT hr)
{
    std::string msg = std::system_category().message(hr);
    while (!msg.empty() && (msg.back() == '\n' || msg.back() == '\r' || msg.back() == ' ' || msg.back() == '.'))
        msg.pop_back();
    return std::format("0x{:08X} ({})", (unsigned)hr, msg);
}

inline bool LoadImageFromDisk(String path, DirectX::ScratchImage& imageOut, DirectX::TexMetadata* metadataOut = nullptr,
                              HRESULT* hrOut = nullptr)
{
    ZoneScoped;
    DirectX::TexMetadata metadata = {};
    HRESULT hr;
    if (path.find(".dds") != -1)      hr = DirectX::LoadFromDDSFile(path.ToWString().c_str(), DirectX::DDS_FLAGS_NONE, &metadata, imageOut);
    else if (path.find(".tga") != -1) hr = DirectX::LoadFromTGAFile(path.ToWString().c_str(), DirectX::TGA_FLAGS_NONE, &metadata, imageOut);
    // IGNORE_SRGB: keep the stored bytes. Without it a PNG with an sRGB chunk (Blender writes one even
    // for Non-Color images) loads as *_SRGB and the BC*_UNORM compression linearises it: normal maps
    // are destroyed and albedo gets decoded twice (the shader already applies SRGBToLinear).
    else                               hr = DirectX::LoadFromWICFile(path.ToWString().c_str(), DirectX::WIC_FLAGS_IGNORE_SRGB, &metadata, imageOut);
    if (metadataOut) *metadataOut = metadata;
    if (hrOut) *hrOut = hr;
    return SUCCEEDED(hr);
}

class TextureLoader
{
public:
    AssetCatalog& catalog;
    explicit TextureLoader(AssetCatalog& catalog) : catalog(catalog) {}

    IWICImagingFactory* wicFactory = NULL;
    IDStorageFactory* factory;
    IDStorageCompressionCodec* compression;
    IDStorageQueue* queue;
    struct DirectStorageSampleTextureMetadataHeader
    {
        D3D12_RESOURCE_DESC resourceDesc;
        DSTORAGE_COMPRESSION_FORMAT compressionFormat;
        uint64_t resourceSizeCompressed;
        uint64_t resourceSizeUncompressed;
        int64_t resourceOffset;
        wchar_t resourceName[MAX_PATH]; // This is the name of the resource this header describes. It's just the file name.
    };

    void On()
    {
		ZoneScoped;
        HRESULT hr;
        CoInitialize(NULL);// Initialize the COM library
        hr = CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wicFactory));// create the WIC factory

        hr = DStorageGetFactory(IID_PPV_ARGS(&factory));

        constexpr uint32_t DEFAULT_THREAD_COUNT = 0;
        hr = DStorageCreateCompressionCodec(DSTORAGE_COMPRESSION_FORMAT_GDEFLATE, DEFAULT_THREAD_COUNT, IID_PPV_ARGS(&compression));

        // Create a DirectStorage queue which will be used to load data into a
        // buffer on the GPU.
        DSTORAGE_QUEUE_DESC queueDesc{};
        queueDesc.Capacity = DSTORAGE_MAX_QUEUE_CAPACITY;
        queueDesc.Priority = DSTORAGE_PRIORITY_NORMAL;
        queueDesc.SourceType = DSTORAGE_REQUEST_SOURCE_FILE;
        queueDesc.Device = gpu.device;

        hr = factory->CreateQueue(&queueDesc, IID_PPV_ARGS(&queue));
    }

    void Off()
    {
		ZoneScoped;
        wicFactory->Release();
        queue->Release();
        compression->Release();
        factory->Release();
    }

    Resource Read(String path, String name)
    {
        ZoneScoped;
        Resource resource = {};

        // TODO : For a serious streaming system, should this be available in a RAM DataBase for super fast access ?
        String metaPath = path.substr(0, path.length() - 4) + ".meta";
        DirectStorageSampleTextureMetadataHeader metadata = {};
        std::ifstream fin(metaPath, std::ios::binary);
        if (!fin.is_open())
        {
            IOs::Log("Texture metadata file not found: {}", metaPath.c_str());
            return resource;
        }

        fin.read((char*)&metadata, sizeof(metadata));
        if (!fin || fin.gcount() != sizeof(metadata))
        {
            IOs::Log("Texture metadata file is invalid: {}", metaPath.c_str());
            return resource;
        }

        resource.Create(metadata.resourceDesc, name, ResourceCategory::AssetTexture);
        if (resource.allocation == nullptr)
            return resource;

        IDStorageFile* fileHandle = nullptr;
        factory->OpenFile(path.ToWString().c_str(), IID_PPV_ARGS(&fileHandle));

        DSTORAGE_REQUEST req = {};
        req.Options.CompressionFormat = metadata.compressionFormat;
        req.Options.SourceType = DSTORAGE_REQUEST_SOURCE_FILE;
        req.Options.DestinationType = DSTORAGE_REQUEST_DESTINATION_MULTIPLE_SUBRESOURCES;
        req.Source.File.Source = fileHandle;
        req.Source.File.Offset = metadata.resourceOffset;
        req.Source.File.Size = (uint)metadata.resourceSizeCompressed;
        req.Destination.Texture.Resource = resource.GetResource();
        req.Destination.MultipleSubresources.Resource = resource.GetResource();
        req.Destination.MultipleSubresources.FirstSubresource = 0;
        req.UncompressedSize = (uint)metadata.resourceSizeUncompressed;

        req.CancellationTag = 0;
        req.Name = (char*)path.c_str();

        queue->EnqueueRequest(&req);
        queue->Submit();

        return resource;
    }

    // Find best compressino for the given asset.
    int64_t CompressExhaustive(std::vector<uint8_t>& compressedDst, const std::vector<uint8_t>& uncompressedSrc, DSTORAGE_COMPRESSION_FORMAT* formatOut)
    {
        ZoneScoped;
        // @todo this much be updated as formats and levels are added.
        DSTORAGE_COMPRESSION_FORMAT supportedFormatMax = DSTORAGE_COMPRESSION_FORMAT_GDEFLATE;
        DSTORAGE_COMPRESSION_FORMAT supportedFormatMin = DSTORAGE_COMPRESSION_FORMAT_NONE;
        DSTORAGE_COMPRESSION supportedFormatLevelMax = DSTORAGE_COMPRESSION_BEST_RATIO;
        DSTORAGE_COMPRESSION supportedFormatLevelMin = DSTORAGE_COMPRESSION_FASTEST;

        int64_t smallestSize = INT64_MAX;

        std::vector<uint8_t> tempCompressedBuffer;

        for (std::underlying_type<DSTORAGE_COMPRESSION_FORMAT>::type format = supportedFormatMin; format <= supportedFormatMax; format++)
        {
            for (std::underlying_type<DSTORAGE_COMPRESSION>::type level = supportedFormatLevelMin; level <= supportedFormatLevelMax; level++)
            {
                int64_t compressedSize = Compress(static_cast<DSTORAGE_COMPRESSION_FORMAT>(format), static_cast<DSTORAGE_COMPRESSION>(level), tempCompressedBuffer, uncompressedSrc);
                if (compressedSize < smallestSize)
                {
                    smallestSize = compressedSize;
                    compressedDst = std::move(tempCompressedBuffer);
                    *formatOut = static_cast<DSTORAGE_COMPRESSION_FORMAT>(format);
                }
            }
        }
        return smallestSize;
    }

    int64_t Compress(DSTORAGE_COMPRESSION_FORMAT format, DSTORAGE_COMPRESSION compressionLevel, std::vector<uint8_t>& compressedDst, const std::vector<uint8_t>& uncompressedSrc)
    {
        ZoneScoped;
        if (format != DSTORAGE_COMPRESSION_FORMAT_NONE)
        {
            IDStorageCompressionCodec* codec;
            if (FAILED(DStorageCreateCompressionCodec(format, std::thread::hardware_concurrency(), IID_PPV_ARGS(&codec))))
            {
                std::wcerr << L"Unable to create compression codec. Check compression format or library version.";
                return -1;
            }

            auto compressedBytesMax = codec->CompressBufferBound(uncompressedSrc.size());
            compressedDst.resize(compressedBytesMax);

            // Note: For now we assume that compression is a benefit, but it might not be. It's best to check the actual compressed size and make a decision.
            size_t compressedBytesActual = 0;
            if (FAILED(codec->CompressBuffer(uncompressedSrc.data(), uncompressedSrc.size(), compressionLevel, compressedDst.data(), compressedDst.size(), &compressedBytesActual)))
            {
                std::wcerr << L"Compression failure.";
                return -1;
            }

            return compressedBytesActual;
        }
        else
        {
            if (compressedDst.size() < uncompressedSrc.size())
            {
                compressedDst.resize(uncompressedSrc.size());
            }
            memcpy(compressedDst.data(), uncompressedSrc.data(), uncompressedSrc.size());
            return uncompressedSrc.size();
        }
    }
    
    bool CreateFileOnDisk(const wchar_t* const path, HANDLE* handleInOut)
    {
        ZoneScoped;
        assert(handleInOut != nullptr);

        // Create files if necessary.
        if (*handleInOut == INVALID_HANDLE_VALUE)
        {
            *handleInOut = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (GetLastError() == ERROR_ALREADY_EXISTS)
            {
                SetLastError(ERROR_SUCCESS); // ignore if already exist.
            }
            else if (GetLastError() != ERROR_SUCCESS)
            {
                std::wcerr << L"Failure to open file: " << path << std::endl;
                return false;
            }
        }

        return true;
    }

    int64_t WriteDataToDisk(const HANDLE fileHandle, const void* const data, const size_t byteCount)
    {
        ZoneScoped;
        LARGE_INTEGER filePointerOrStatus{ 0 };
        filePointerOrStatus.LowPart = SetFilePointer(fileHandle, 0, &filePointerOrStatus.HighPart, FILE_CURRENT);

        size_t totalBytesWritten = 0;
        const char* dataPtr = (char*)data;
        size_t bytesRemaining = byteCount;

        while (bytesRemaining > 0)
        {
            DWORD bytesToWrite = static_cast<DWORD>(std::min((uint)bytesRemaining, MAXDWORD));
            DWORD bytesWrittenThisCall = 0;
            if (WriteFile(fileHandle, dataPtr + totalBytesWritten, bytesToWrite, &bytesWrittenThisCall, NULL))
            {
                bytesRemaining -= bytesWrittenThisCall;
                dataPtr += bytesWrittenThisCall;
            }
            else
            {
                return -1;
            }
        }

        // Return prior offset in current file so we know where the data is located.
        return filePointerOrStatus.QuadPart;
    }

    // Bump when the import pipeline changes what ends up in a .tex, so old entries get rebuilt.
    // 2: PNG/JPG sRGB metadata ignored (bytes stored as-is, the shader decodes colour textures);
    //    before, sRGB-tagged images were linearised on import: normal maps broke, albedo was
    //    decoded twice.
    static constexpr uint32_t TextureCacheVersion = 2;

    String CacheVersionPath(assetID id)
    {
        return std::format("{}{}.texver", catalog.assetsPath.c_str(), id.hash);
    }

    assetID IsCached(String name)
    {
        ZoneScoped;
        String path;
        assetID id;
        id.hash = std::hash<std::string>{}(name);
        path = std::format("{}{}.tex", catalog.assetsPath.c_str(), id.hash);

        std::ifstream fin(path, std::ios::binary);
        if (fin.is_open())
        {
            fin.close();

            // Rebuild a stale entry when its source is at hand: written by an older import
            // pipeline, or the source image changed since. Without a source, keep what we have.
            String source = catalog.FindInImportPath(name);
            if (!source.empty())
            {
                uint32_t version = 0;
                std::ifstream ver(CacheVersionPath(id), std::ios::binary);
                if (ver.is_open())
                    ver.read((char*)&version, sizeof(version));
                std::error_code ec1, ec2;
                auto srcTime = std::filesystem::last_write_time((std::string)source, ec1);
                auto texTime = std::filesystem::last_write_time((std::string)path, ec2);
                bool newerSource = !ec1 && !ec2 && srcTime > texTime;
                if (version != TextureCacheVersion || newerSource)
                {
                    IOs::Log("  texture '{}': cached copy is stale ({}), rebuilding", name.c_str(),
                             version != TextureCacheVersion ? "older import version" : "source image changed");
                    return assetID::Invalid;
                }
            }
            return catalog.Add(path, name, id);
            //return id;
        }
        return assetID::Invalid;
    }

    // mix of directXTex and
    //https://github.com/GPUOpen-LibrariesAndSDKs/DirectStorageSample/blob/main/src/TextureConverter/TextureConverter.cpp#L273
    // logMisses = false for speculative lookups (alternate extensions) so only real misses are logged
    assetID Write(String name, bool logMisses = true)
    {
        ZoneScoped;
        bool compressionExhaustive = false;
        DSTORAGE_COMPRESSION_FORMAT compressionFormat = DSTORAGE_COMPRESSION_FORMAT_GDEFLATE;
        DSTORAGE_COMPRESSION compressionLevel = DSTORAGE_COMPRESSION_BEST_RATIO;

        String path;
        assetID id;
        id.hash = std::hash<std::string>{}(name);
        path = std::format("{}{}.dds", catalog.assetsPath.c_str(), id.hash);

        String originalPath = catalog.FindInImportPath(name);
        if (originalPath.empty())
        {
            if (logMisses)
                IOs::Log("  texture '{}': no file with that name under import path '{}' (lookup is by file "
                         "name only, case-insensitive)", name.c_str(), catalog.importPath.c_str());
            return assetID::Invalid;
        }

        DirectX::TexMetadata metadata;
        DirectX::ScratchImage imageOriginal;
        bool needCompression = originalPath.find(".dds") == -1;

        HRESULT hr;
        {
            ZoneScopedN("LoadImage");
            HRESULT loadHr = S_OK;
            LoadImageFromDisk(originalPath, imageOriginal, &metadata, &loadHr);
            hr = loadHr;
        }
        if (FAILED(hr))
        {
            std::error_code ec;
            auto bytes = std::filesystem::file_size((std::string)originalPath, ec);
            IOs::Log("  texture '{}': found '{}' ({} bytes) but the image loader failed: {}",
                     name.c_str(), originalPath.c_str(), ec ? 0 : (unsigned long long)bytes, HResultText(hr));
            return assetID::Invalid;
        }
        IOs::Log("  texture '{}': loaded '{}' {}x{} format {} mips {}", name.c_str(), originalPath.c_str(),
                 metadata.width, metadata.height, (int)metadata.format, metadata.mipLevels);

        if (!metadata.mipLevels || !metadata.arraySize)
            hr = E_INVALIDARG;

        if ((metadata.width > UINT32_MAX) || (metadata.height > UINT32_MAX)
            || (metadata.mipLevels > UINT16_MAX) || (metadata.arraySize > UINT16_MAX))
            hr = E_INVALIDARG;

        DirectX::ScratchImage* image = &imageOriginal;

        /*
        DirectX::ScratchImage converted;
        {
            ZoneScopedN("Convert");
            DirectX::Convert(image->GetImages(), image->GetImageCount(), metadata, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_DEFAULT, 0, converted);
            metadata = converted.GetMetadata();
            image = &converted;
        }
        */

        DirectX::ScratchImage mipChain;
        {
            ZoneScopedN("Mips");
            DirectX::GenerateMipMaps(image->GetImages(), image->GetImageCount(), metadata, DirectX::TEX_FILTER_DEFAULT, 0, mipChain);
            metadata = mipChain.GetMetadata();
            image = &mipChain;
        }

        DirectX::ScratchImage imageBC;
        if (needCompression)
        {
            DXGI_FORMAT compressFormat = metadata.GetAlphaMode() == DirectX::TEX_ALPHA_MODE_OPAQUE ? DXGI_FORMAT_BC1_UNORM : DXGI_FORMAT_BC7_UNORM;
            DirectX::TEX_COMPRESS_FLAGS compressFlag = compressFormat == DXGI_FORMAT_BC1_UNORM ? DirectX::TEX_COMPRESS_UNIFORM : DirectX::TEX_COMPRESS_BC7_QUICK;
            hr = DirectX::Compress(image->GetImages(), image->GetImageCount(), image->GetMetadata(), compressFormat, compressFlag | DirectX::TEX_COMPRESS_PARALLEL, DirectX::TEX_THRESHOLD_DEFAULT, imageBC);
            if (FAILED(hr))
            {
                IOs::Log("  texture '{}': compression of '{}' to {} failed: {}", name.c_str(), originalPath.c_str(),
                         compressFormat == DXGI_FORMAT_BC1_UNORM ? "BC1" : "BC7", HResultText(hr));
                return assetID::Invalid;
            }
            //DirectX::SaveToDDSFile(imageBC.GetImages(), imageBC.GetImageCount(), imageBC.GetMetadata(), DirectX::DDS_FLAGS_NONE, path.ToWString().c_str());
            metadata = imageBC.GetMetadata();
            image = &imageBC;
        }


        // Create resource desc.
        UINT subresourceCount = (uint)(std::max(metadata.arraySize, metadata.depth) * metadata.mipLevels);
        D3D12_RESOURCE_DESC resourceDesc{};
        resourceDesc.Dimension = metadata.depth > 1 ? D3D12_RESOURCE_DIMENSION_TEXTURE3D : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        resourceDesc.Alignment = 0;
        resourceDesc.Width = (uint)metadata.width;
        resourceDesc.Height = (uint)metadata.height;
        resourceDesc.DepthOrArraySize = (unsigned short int)std::max(metadata.arraySize, metadata.depth);
        resourceDesc.MipLevels = (unsigned short int)metadata.mipLevels;
        resourceDesc.Format = metadata.format;
        resourceDesc.SampleDesc = { 1, 0 };
        resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
        resourceDesc.Flags = D3D12_RESOURCE_FLAG_NONE;

        std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> subresourceFootprints(subresourceCount);
        std::vector<UINT> subresourceRowsCount(subresourceCount);
        std::vector<UINT64> subresourceRowByteCount(subresourceCount);
        UINT64 subresourceTotalByteCount = 0;

        // Determine layout for disk.
        gpu.device->GetCopyableFootprints(&resourceDesc
            , 0, subresourceCount
            , 0, &subresourceFootprints[0]
            , &subresourceRowsCount[0]
            , &subresourceRowByteCount[0]
            , &subresourceTotalByteCount);

        // Allocate memory to copy into.
        std::vector<uint8_t> textureData(subresourceTotalByteCount, 255);

        {
            ZoneScopedN("COPY");
            // copy texture data...
            // D3D12 pads each row to 256 bytes and each subresource to 512, while DirectXTex rows are
            // tightly packed (rowPitch), so copy row by row (rows are block rows for BC formats).
            // Subresource order (mip + item * mipLevels) matches ScratchImage's item-major layout.
            const bool is3D = metadata.dimension == DirectX::TEX_DIMENSION_TEXTURE3D;
            for (UINT subResourceIdx = 0; subResourceIdx < subresourceCount; subResourceIdx++)
            {
                const auto& footprint = subresourceFootprints[subResourceIdx].Footprint;
                const size_t mip = subResourceIdx % metadata.mipLevels;
                const size_t item = subResourceIdx / metadata.mipLevels;
                const size_t rowCount = subresourceRowsCount[subResourceIdx];
                const size_t rowBytes = subresourceRowByteCount[subResourceIdx];
                uint8_t* dstSlice = textureData.data() + subresourceFootprints[subResourceIdx].Offset;

                for (uint z = 0; z < footprint.Depth; z++)
                {
                    const DirectX::Image* src = is3D ? image->GetImage(mip, 0, z) : image->GetImage(mip, item, 0);
                    if (!src)
                        continue;
                    const size_t copyBytes = std::min(rowBytes, src->rowPitch);
                    uint8_t* dst = dstSlice + z * rowCount * footprint.RowPitch;
                    for (size_t y = 0; y < rowCount; y++)
                        memcpy(dst + y * footprint.RowPitch, src->pixels + y * src->rowPitch, copyBytes);
                }
            }
        }

        HANDLE metadataFileHandle = INVALID_HANDLE_VALUE;
        path = std::format("{}{}.meta", catalog.assetsPath.c_str(), id.hash);
        if (!CreateFileOnDisk(path.ToWString().c_str(), &metadataFileHandle))
        {
            return assetID::Invalid;
        }

        HANDLE texturedataFileHandle = INVALID_HANDLE_VALUE;
        path = std::format("{}{}.tex", catalog.assetsPath.c_str(), id.hash);
        if (!CreateFileOnDisk(path.ToWString().c_str(), &texturedataFileHandle))
        {
            return assetID::Invalid;
        }

        std::vector<uint8_t> gpuData;
        int64_t gpuDataSize = -1;
        if (compressionExhaustive)
        {
            gpuDataSize = CompressExhaustive(gpuData, textureData, &compressionFormat);
        }
        else if (compressionFormat != DSTORAGE_COMPRESSION_FORMAT_NONE)
        {
            // compression enabled.
            gpuData.resize(textureData.size());
            gpuDataSize = Compress(compressionFormat, compressionLevel, gpuData, textureData);
            if (gpuDataSize == -1)
            {
                IOs::Log("Failed to compress image: {}", path.c_str());
                return assetID::Invalid;
            }

            if ((uint)textureData.size() <= (uint)gpuDataSize)
            {
                // Turns out compression didn't help us at all. TODO: Determine threshold at which compression should be disabled.
                IOs::Log("Compression ineffective for {}", path.c_str());
            }
        }
        else
        {
            // no compression... avoiding allocation.
            gpuData = std::move(textureData);
            gpuDataSize = gpuData.size();
            if (gpuDataSize == 0)
            {
                return assetID::Invalid;
            }
        }

        // Write GPU Data and obtain offset to data.
        int64_t textureDataOffsetOnDisk = WriteDataToDisk(texturedataFileHandle, gpuData.data(), gpuDataSize);

        // Assemble metadata.
        DirectStorageSampleTextureMetadataHeader metadataDS;
        metadataDS.resourceDesc = resourceDesc;
        metadataDS.resourceSizeCompressed = gpuDataSize; // will be same as uncompressed size without compression.
        metadataDS.resourceSizeUncompressed = subresourceTotalByteCount;
        metadataDS.compressionFormat = compressionFormat;
        wcsncpy(metadataDS.resourceName, name.ToWString().c_str(), std::extent_v<decltype(metadataDS.resourceName)> -1);
        metadataDS.resourceName[std::extent_v<decltype(metadataDS.resourceName)> -1] = '\0'; // ensure truncation.
        metadataDS.resourceOffset = textureDataOffsetOnDisk;
        assert((textureDataOffsetOnDisk % 4096) == 0);

        // Write CPU Data.
        WriteDataToDisk(metadataFileHandle, &metadataDS, sizeof(metadataDS));

        // Align next write for Texture data.

        // now align the data..
        int64_t unalignedOffset = WriteDataToDisk(texturedataFileHandle, nullptr, 0);
        char zeroData[4096];
        int64_t dataAlignmentBytes = ((unalignedOffset + 4095) & (~4096 + 1)) - unalignedOffset;
        (void)WriteDataToDisk(texturedataFileHandle, zeroData, dataAlignmentBytes);

        CloseHandle(metadataFileHandle);
        CloseHandle(texturedataFileHandle);

        {
            std::ofstream ver(CacheVersionPath(id), std::ios::binary | std::ios::trunc);
            ver.write((const char*)&TextureCacheVersion, sizeof(TextureCacheVersion));
        }

        path = std::format("{}{}.tex", catalog.assetsPath.c_str(), id.hash);
        return catalog.Add(path, name, id);
    }

    // Generic "import this file (by name, resolved via FindInImportPath) as a texture asset"
    // entry point, factored out of MeshLoader::CreateOrLoadTexture's IsCached/Write/entity-creation
    // sequence so non-Assimp callers (e.g. the editor's texture picker) can reuse it directly.
    Components::Handle<Components::Texture> ImportByName(String texName)
    {
        ZoneScoped;
        assetID id = IsCached(texName);
        if (id == assetID::Invalid)
            id = Write(texName);
        if (id == assetID::Invalid)
        {
            IOs::Log("Fail to import texture {}", texName.c_str());
            return Components::Handle<Components::Texture>{ entityInvalid };
        }

        World::Entity ent;
        ent.Make(Components::Texture::mask | Components::Name::mask);
        strcpy_s(ent.Get<Components::Name>().name, 256, texName.c_str());
        ent.Get<Components::Texture>().id = id;
        return Components::Handle<Components::Texture>{ ent };
    }
};

class MeshLoader
{
public:
    AssetCatalog& catalog;
    explicit MeshLoader(AssetCatalog& catalog) : catalog(catalog) {}


    struct MeshOriginal
    {
        std::vector<uint> indices;
        std::vector<Vertex> vertices;
        float4 boundingSphere;
    };

	void On()
	{
		ZoneScoped;
	}

	void Off()
	{
		ZoneScoped;
	}

    static const uint32_t MeshFileMagic = 0x4853454D;   // 'MESH'
    static const uint32_t MeshFileVersion = 3;          // 2 : AABB + GPU-packed vertices, 3 : meshlet normal cone

    MeshData Read(String path)
    {
		ZoneScoped;
        MeshData mesh;

        std::ifstream fin(path, std::ios::binary);
        if (fin.is_open())
        {
            uint32_t magic = 0, version = 0;
            fin.read((char*)&magic, sizeof(magic));
            fin.read((char*)&version, sizeof(version));
            if (magic != MeshFileMagic || version != MeshFileVersion)
            {
                IOs::Log("{} was written by another version of the mesh format (magic {:#x}, version {}, expected {}) : delete the project cache folder and re-import", path.c_str(), magic, version, MeshFileVersion);
                return mesh;
            }

            fin.read((char*)&mesh.boundingSphere, sizeof(mesh.boundingSphere));
            fin.read((char*)&mesh.aabbMin, sizeof(mesh.aabbMin));
            fin.read((char*)&mesh.aabbExtent, sizeof(mesh.aabbExtent));
#define READ_VECTOR(vector)  { size_t size; fin.read((char*)&size, sizeof(size)); vector.resize(size); fin.read((char*)&vector[0], size * sizeof(vector[0])); }
            READ_VECTOR(mesh.vertices);
            uint lodCount = (uint)mesh.LODs.size();
            fin.read((char*)&lodCount, sizeof(uint));
            mesh.LODs.resize(lodCount);
            for (uint i = 0; i < mesh.LODs.size(); i++)
            {
                auto& lod = mesh.LODs[i];
                READ_VECTOR(lod.meshlets);
                READ_VECTOR(lod.meshlet_triangles);
                READ_VECTOR(lod.meshlet_vertices);
                READ_VECTOR(lod.indices);
            }
            fin.close();
        }

        return mesh;
    }

    assetID Write(MeshData& mesh, String name)
    {
        ZoneScoped;
        String path;
        assetID id;
        id.hash = std::hash<std::string>{}(name);
        path = std::format("{}{}.mesh", catalog.assetsPath.c_str(), id.hash);

        // Import always rebuilds the cache entry. A previous {hash}.omm sidecar is indexed by the
        // old triangles: drop it, the import-time bake rewrites it if this mesh still needs one.
        {
            std::error_code ec;
            std::filesystem::remove((std::string)OMMPath(path), ec);
        }

        std::ofstream fout(path, std::ios::binary);
        if (fout.is_open())
        {
            fout.write((char*)&MeshFileMagic, sizeof(MeshFileMagic));
            fout.write((char*)&MeshFileVersion, sizeof(MeshFileVersion));
            fout.write((char*)&mesh.boundingSphere, sizeof(mesh.boundingSphere));
            fout.write((char*)&mesh.aabbMin, sizeof(mesh.aabbMin));
            fout.write((char*)&mesh.aabbExtent, sizeof(mesh.aabbExtent));
#define WRITE_VECTOR(vector)  { size_t size = vector.size(); fout.write((char*)&size, sizeof(size)); fout.write((char*)&vector[0], size * sizeof(vector[0])); }
            WRITE_VECTOR(mesh.vertices);
            uint lodCount = (uint)mesh.LODs.size();
            fout.write((char*)&lodCount, sizeof(uint));
            for (uint i = 0; i < mesh.LODs.size(); i++)
            {
                auto& lod = mesh.LODs[i];
                WRITE_VECTOR(lod.meshlets);
                WRITE_VECTOR(lod.meshlet_triangles);
                WRITE_VECTOR(lod.meshlet_vertices);
                WRITE_VECTOR(lod.indices);
            }
            fout.close();
        }

        String metaPath = std::format("{}{}.meta", catalog.assetsPath.c_str(), id.hash);
        std::ofstream meta(metaPath, std::ios::binary);
        if (meta.is_open())
        {
            uint32_t type = (uint32_t)AssetCatalog::AssetType::mesh;
            uint32_t nameLen = (uint32_t)name.size();
            meta.write((char*)&type, sizeof(type));
            meta.write((char*)&nameLen, sizeof(nameLen));
            meta.write(name.c_str(), nameLen);
            meta.close();
        }

        catalog.Add(path, name, id);
        catalog.DropResident(id); // already streamed in this session -> reload the new geometry
        return id;
    }

    // {hash}.omm sidecar next to the {hash}.mesh cache entry: baked opacity-micromap data,
    // written at import by the OMM bake and consumed by MeshStorage::LoadBLAS.
    static constexpr uint32_t ommMagic = 0x4D4D4F53; // 'SOMM'
    static constexpr uint32_t ommVersion = 2; // 2: LOD0 only, no per-LOD sections

    static String OMMPath(String meshPath)
    {
        std::string p = meshPath;
        return String(p.substr(0, p.find_last_of('.')) + ".omm");
    }

    static bool ReadOMM(String meshPath, OMMData& omm)
    {
        ZoneScoped;
        std::ifstream fin((std::string)OMMPath(meshPath), std::ios::binary);
        if (!fin.is_open())
            return false;

        uint32_t magic = 0, version = 0, hasData = 0;
        fin.read((char*)&magic, sizeof(magic));
        fin.read((char*)&version, sizeof(version));
        if (magic != ommMagic || version != ommVersion)
            return false;
        fin.read((char*)&omm.textureHash, sizeof(omm.textureHash));
        fin.read((char*)&omm.alphaThreshold, sizeof(omm.alphaThreshold));
        fin.read((char*)&hasData, sizeof(hasData)); // 0 == the "checked, nothing to gain" marker
        if (hasData == 0)
            return false;
        fin.read((char*)&omm.indexFormat, sizeof(omm.indexFormat));
        READ_VECTOR(omm.indices);
        READ_VECTOR(omm.descs);
        READ_VECTOR(omm.histogram);
        READ_VECTOR(omm.arrayData);
        return fin.good() && omm.IsValid();
    }

    static void WriteOMM(String meshPath, OMMData& omm)
    {
        ZoneScoped;
        std::ofstream fout((std::string)OMMPath(meshPath), std::ios::binary);
        if (!fout.is_open())
            return;

        uint32_t hasData = omm.IsValid() ? 1 : 0;
        fout.write((char*)&ommMagic, sizeof(ommMagic));
        fout.write((char*)&ommVersion, sizeof(ommVersion));
        fout.write((char*)&omm.textureHash, sizeof(omm.textureHash));
        fout.write((char*)&omm.alphaThreshold, sizeof(omm.alphaThreshold));
        fout.write((char*)&hasData, sizeof(hasData));
        if (hasData == 0)
            return;
        fout.write((char*)&omm.indexFormat, sizeof(omm.indexFormat));
        WRITE_VECTOR(omm.indices);
        WRITE_VECTOR(omm.descs);
        WRITE_VECTOR(omm.histogram);
        WRITE_VECTOR(omm.arrayData);
    }

    // also DirectXMesh can do meshlets https://github.com/microsoft/DirectXMesh
    MeshData Process(MeshOriginal& originalMesh, uint LODLevelMin, uint LODLevelMax)
    {
		ZoneScoped;
        MeshData optimizedMesh;
        PackMeshVertices(originalMesh.vertices, optimizedMesh);
        optimizedMesh.boundingSphere = originalMesh.boundingSphere;

        const float cone_weight = 0.5f;

        //meshopt_generateVertexRemap

        for (uint lodindex = LODLevelMin; lodindex <= LODLevelMax; lodindex++)
        {
            auto& lod = optimizedMesh.LODs.emplace_back();

            float threshold = lodindex == 0 ? 1.0f : (float)pow(0.25f, lodindex);
            size_t target_index_count = size_t(originalMesh.indices.size() * threshold);
            // meshopt stops at whichever of target_index_count / target_error it hits first, and a flat
            // 1% error cap kept the coarse LODs from getting anywhere near their index targets: let the
            // allowed error (relative to the mesh extent) grow per LOD -- 1%, 2%, 5%, 12.5%
            float target_error = lodindex == 0 ? 1e-2f : 0.02f * (float)pow(2.5f, lodindex - 1);

            lod.indices.resize(originalMesh.indices.size());
            float lod_error = 0.f;
            uint newIndexCount = (uint)meshopt_simplify(&lod.indices[0], originalMesh.indices.data(), originalMesh.indices.size(), &originalMesh.vertices[0].px, originalMesh.vertices.size(), sizeof(Vertex), target_index_count, target_error, /* options= */ 0, &lod_error);
            if (newIndexCount == 0)
            {
                optimizedMesh.LODs.pop_back();
                break;
            }
            lod.indices.resize(newIndexCount);

            size_t max_meshlets = meshopt_buildMeshletsBound(lod.indices.size(), HLSL::max_vertices, HLSL::max_triangles);
            std::vector<meshopt_Meshlet> meshopt_meshlets(max_meshlets);
            std::vector<unsigned int> meshlet_vertices(max_meshlets * HLSL::max_vertices);
            std::vector<unsigned char> meshlet_triangles(max_meshlets * HLSL::max_triangles * 3);

            size_t meshlet_count = meshopt_buildMeshlets(meshopt_meshlets.data(), meshlet_vertices.data(), meshlet_triangles.data(), lod.indices.data(), lod.indices.size(), &originalMesh.vertices[0].px, originalMesh.vertices.size(), sizeof(Vertex), HLSL::max_vertices, HLSL::max_triangles, cone_weight);

            std::vector<Meshlet> meshlets(meshlet_count);
            meshlets.resize(meshlet_count);
            for (uint i = 0; i < meshlet_count; i++)
            {
                auto& m = meshopt_meshlets[i];
                meshopt_optimizeMeshlet(&meshlet_vertices[m.vertex_offset], &meshlet_triangles[m.triangle_offset], m.triangle_count, m.vertex_count);
                meshopt_Bounds bounds = meshopt_computeMeshletBounds(&meshlet_vertices[m.vertex_offset], &meshlet_triangles[m.triangle_offset], m.triangle_count, &originalMesh.vertices[0].px, originalMesh.vertices.size(), sizeof(Vertex));

                meshlets[i].triangleCount = m.triangle_count;
                meshlets[i].triangleOffset = m.triangle_offset;
                meshlets[i].vertexCount = m.vertex_count;
                meshlets[i].vertexOffset = m.vertex_offset;
                meshlets[i].boundingSphere = float4(bounds.center[0], bounds.center[1], bounds.center[2], bounds.radius);
                meshlets[i].cone = float4(bounds.cone_axis[0], bounds.cone_axis[1], bounds.cone_axis[2], bounds.cone_cutoff);
            }

            const meshopt_Meshlet& last = meshopt_meshlets[meshlet_count - 1];
            meshlet_vertices.resize(last.vertex_offset + last.vertex_count);
            meshlet_triangles.resize(last.triangle_offset + ((last.triangle_count * 3 + 3) & ~3));
            //meshopt_meshlets.resize(meshlet_count);

            lod.meshlets = meshlets;
            lod.meshlet_vertices = meshlet_vertices;
            lod.meshlet_triangles = meshlet_triangles;
            lod.indices = lod.indices;
        
            for (uint i = 0; i < lod.meshlets.size(); i++)
            {
                seedAssert(lod.meshlets[i].vertexCount > 0);
                seedAssert(lod.meshlets[i].triangleCount > 0);
                seedAssert(lod.meshlets[i].vertexCount <= HLSL::max_vertices);
                seedAssert(lod.meshlets[i].triangleCount <= HLSL::max_triangles);
                seedAssert(lod.meshlets[i].vertexOffset < lod.meshlet_vertices.size());
                seedAssert(lod.meshlets[i].triangleOffset < lod.meshlet_triangles.size());
                //IOs::Log("V {} | T {}", lod.meshlets[i].vertexCount, lod.meshlets[i].triangleCount);
            }
        }

        return optimizedMesh;

    }

    // Milestone 1 terrain (plan step 2): generates a flat XZ-plane grid (Y=0), spacing meters/vertex,
    // 'size' meters square, and registers it through the SAME upload path as imported meshes
    // (Process -> Write -> AssetLibrary) so it gets meshlet-ized identically (8-bit meshlet indices,
    // SNORM16 quantized positions -- no new mesh format code). Grid is centered on the origin so the
    // quadtree (World.h Systems::TerrainStreaming) can position/scale instances of it directly.
    // Called from the "Build Grid Mesh" editor button (Components::TerrainPropertyDraw, Editor.h) and re-running it replaces the terrain's Handle<Mesh>.
    Components::Handle<Components::Mesh> BuildTerrainGridMesh(float spacing, float size)
    {
        ZoneScoped;

        if (spacing < 0.001f) spacing = 0.001f;
        if (size < spacing) size = spacing;

        uint count = (uint)roundf(size / spacing) + 1;
        if (count < 2) count = 2;

        // The requested spacing only sets the vertex COUNT; the actual per-vertex step must be
        // recomputed from size/(count-1) so the grid exactly spans [-size/2, size/2]. Using the
        // requested spacing directly here would fall short (or overshoot) whenever size isn't an
        // exact multiple of it, since (count-1)*spacing != size in that case -- the mesh would then
        // cover less (or more) than its authored "size", which every quadtree node's Transform scale
        // assumes it does exactly, producing gaps (or overlaps) between neighboring node patches.
        float actualSpacing = size / (float)(count - 1);

        MeshOriginal originalMesh;
        originalMesh.vertices.resize((size_t)count * (size_t)count);

        float half = size * 0.5f;
        for (uint z = 0; z < count; z++)
        {
            for (uint x = 0; x < count; x++)
            {
                Vertex& v = originalMesh.vertices[z * count + x];
                v = {};
                v.px = -half + x * actualSpacing;
                v.py = 0.0f;
                v.pz = -half + z * actualSpacing;
                v.nx = 0; v.ny = 1; v.nz = 0;
                v.tx = 1; v.ty = 0; v.tz = 0;
                v.bx = 0; v.by = 0; v.bz = 1;
                v.u = (float)x / (float)(count - 1);
                v.v = (float)z / (float)(count - 1);
                v.u1 = v.u; v.v1 = v.v;
            }
        }

        originalMesh.indices.resize((size_t)(count - 1) * (size_t)(count - 1) * 6);
        uint idx = 0;
        for (uint z = 0; z < count - 1; z++)
        {
            for (uint x = 0; x < count - 1; x++)
            {
                uint i0 = z * count + x;
                uint i1 = z * count + x + 1;
                uint i2 = (z + 1) * count + x;
                uint i3 = (z + 1) * count + x + 1;
                originalMesh.indices[idx++] = i0;
                originalMesh.indices[idx++] = i2;
                originalMesh.indices[idx++] = i1;
                originalMesh.indices[idx++] = i1;
                originalMesh.indices[idx++] = i2;
                originalMesh.indices[idx++] = i3;
            }
        }

        float3 minBB(-half, 0.0f, -half);
        float3 maxBB(half, 0.0f, half);
        float3 center = (minBB + maxBB) * 0.5f;
        float radius = length(minBB - maxBB) * 0.5f;
        originalMesh.boundingSphere = float4(center, radius);

        // Single LOD (0..0): the quadtree supplies LOD via node footprint / instance scale (coarser
        // nodes reuse this same mesh at a larger world-space scale -- the clipmap trick), so a
        // mesh-level LOD chain isn't needed for this milestone.
        MeshData meshData = Process(originalMesh, 0, 0);
        assetID id = Write(meshData, std::format("TerrainGrid_{}_{}", spacing, size));

        World::Entity ent;
        ent.Make(Components::Mesh::mask);
        ent.Get<Components::Mesh>().id = id;

        return Components::Handle<Components::Mesh>{ ent };
    }
};


// ---------------- OMM bake core ----------------
// Shared by the import-time bake (SceneLoader::BakeOMM, for sources that reference their albedo)
// and the runtime OMMBaker (for textures assigned in-engine, where the mesh<->texture pairing
// only exists in the world). Bakes opacity micromaps against the albedo alpha and writes the
// {hash}.omm sidecar consumed by MeshStorage::LoadBLAS.
namespace OMMBake
{
    // Per-mesh CPU bake budget, in the SDK's own workload unit (number of micro-triangle / texel
    // tests). The SDK's reference point is 1<<28 ~ "a total of 256 1k textures"; 1<<26 is about
    // four 4k textures covered once, and a foliage atlas baked at mip 1 lands near 4M, so there
    // is roughly 16x headroom before a mesh is rejected. Over budget the baker first degrades
    // quality to fit and only fails with WORKLOAD_TOO_BIG as a last resort.
    // Calibrate against the "OMM bake:" log lines below before tightening.
    static constexpr uint64_t maxWorkloadSize = 1ull << 26;
    // Output budget. Over it the baker downsamples its least valuable blocks rather than failing.
    static constexpr uint32_t maxArrayDataSize = 8u << 20;
    // Micro-triangle count is 4^level, so 6 -> 4096, which is 1 KB of OC1_4_State per micromap.
    static constexpr uint8_t maxSubdivisionLevel = 6;
    // The baker picks a per-triangle subdivision level targeting one micro-triangle per
    // (scale x scale) texel area. 2 is the SDK default, spelled out because EstimateWorkload
    // has to model it.
    static constexpr float dynamicSubdivisionScale = 2.0f;
    // Weed out OMMs that resolve almost nothing: they cost array data and OMM build time for a
    // primitive that still ends up in the any-hit shader.
    static constexpr float rejectionThreshold = 0.1f;

    // Estimate of the bake cost in the same unit as maxWorkloadSize, from data already in hand:
    // per triangle the baker evaluates 4^N micro-triangles with N chosen so that each covers
    // about scale^2 texels, and has to test every texel underneath them, so the cost per triangle
    // is ~max(microTriangles, texelsCovered). Instrumentation only for now -- logged next to the
    // measured bake time so the budget above can be calibrated from real imports rather than
    // guessed. Triangle count alone is a poor proxy: 200k tiny-UV triangles are cheap, while 600
    // triangles whose UVs tile a 4k albedo are not.
    inline uint64_t EstimateWorkload(const MeshData& mesh, uint texWidth, uint texHeight)
    {
        ZoneScoped;
        if (mesh.LODs.size() == 0)
            return 0;

        const uint64_t maxMicroTriangles = 1ull << (2 * maxSubdivisionLevel);
        const double texels = (double)texWidth * (double)texHeight;
        const double texelsPerMicroTriangle = dynamicSubdivisionScale * dynamicSubdivisionScale;

        uint64_t total = 0;
        const std::vector<unsigned int>& indices = mesh.LODs[0].indices;
        for (size_t i = 0; i + 2 < indices.size(); i += 3)
        {
            const VertexPacked& a = mesh.vertices[indices[i + 0]];
            const VertexPacked& b = mesh.vertices[indices[i + 1]];
            const VertexPacked& c = mesh.vertices[indices[i + 2]];
            double uvArea = fabs((b.u - a.u) * (c.v - a.v) - (c.u - a.u) * (b.v - a.v)) * 0.5;
            double texelArea = uvArea * texels;

            uint64_t microTriangles = (uint64_t)ceil(texelArea / texelsPerMicroTriangle);
            if (microTriangles < 1) microTriangles = 1;
            if (microTriangles > maxMicroTriangles) microTriangles = maxMicroTriangles;
            uint64_t texelTests = (uint64_t)texelArea;

            total += microTriangles > texelTests ? microTriangles : texelTests;
        }
        return total;
    }

    // The RT any-hit samples the albedo at one fixed mip -- common.hlsl's GetSurfaceData does
    // SampleLevel(samplerLinear, uv, 1) under RAY_DISPATCH -- so that is the only mip worth
    // baking against, as a single-mip texture. Feeding the whole chain instead makes the bake
    // conservative across mips nothing samples: more texel tests for a worse result, since a
    // conservative OMM resolves fewer triangles to pure Opaque/Transparent and leaves more
    // Unknown states behind, which is exactly the RT win we are after.
    // Returns the alpha plane of that mip plus its dimensions.
    inline bool ExtractBakeMipAlpha(const DirectX::ScratchImage& image, std::vector<uint8_t>& alphaOut, uint& widthOut, uint& heightOut)
    {
        ZoneScoped;

        // a source that already carries a chain (.dds) has the mip; otherwise halve mip 0.
        // The runtime texture's own mip 1 comes from the texture pipeline, so this is an
        // approximation of it either way -- harmless for a 0.5 alpha test under linear filtering.
        bool hasBakeMip = image.GetMetadata().mipLevels > 1;
        const DirectX::Image* src = image.GetImage(0, hasBakeMip ? 1 : 0, 0);
        if (src == nullptr)
            return false;

        DirectX::ScratchImage rgba;
        if (DirectX::IsCompressed(src->format))
        {
            if (FAILED(DirectX::Decompress(*src, DXGI_FORMAT_R8G8B8A8_UNORM, rgba)))
                return false;
        }
        else if (src->format != DXGI_FORMAT_R8G8B8A8_UNORM)
        {
            if (FAILED(DirectX::Convert(*src, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, rgba)))
                return false;
        }
        else if (FAILED(rgba.InitializeFromImage(*src)))
            return false;

        const DirectX::Image* mip = rgba.GetImage(0, 0, 0);
        if (!hasBakeMip && mip->width >= 2 && mip->height >= 2)
        {
            DirectX::ScratchImage halved;
            if (FAILED(DirectX::Resize(*mip, mip->width / 2, mip->height / 2, DirectX::TEX_FILTER_DEFAULT, halved)))
                return false;
            rgba = std::move(halved);
            mip = rgba.GetImage(0, 0, 0);
        }

        widthOut = (uint)mip->width;
        heightOut = (uint)mip->height;
        alphaOut.resize(mip->width * mip->height);
        for (size_t y = 0; y < mip->height; y++)
            for (size_t x = 0; x < mip->width; x++)
                alphaOut[y * mip->width + x] = mip->pixels[y * mip->rowPitch + x * 4 + 3];
        return true;
    }

    // image is consumed. Bakes LOD0 only -- see OMMData. ALWAYS writes the sidecar: an empty one
    // is the "checked, nothing to gain" marker that stops the runtime baker from retrying every
    // run (an all-opaque texture bakes to special indices only, which is not worth building).
    // NOTE: a budget rejection writes that same empty marker, so raising maxWorkloadSize needs
    // the {hash}.omm sidecars deleted to take effect until the header records the budget used.
    inline void BakeAndWrite(DirectX::ScratchImage&& image, uint64_t textureHash, MeshData& mesh, String meshPath)
    {
        ZoneScoped;
        OMMData ommData;
        ommData.textureHash = textureHash;
        ommData.alphaThreshold = 0.5f;

        // instrumentation: the axes the workload budget has to be calibrated on
        uint sourceWidth = (uint)image.GetMetadata().width;
        uint sourceHeight = (uint)image.GetMetadata().height;
        uint bakeWidth = 0, bakeHeight = 0;
        uint64_t estimatedWorkload = 0;
        double prepMs = 0.0, bakeMs = 0.0;
        const char* outcome = mesh.LODs.size() == 0 ? "skipped: mesh has no LOD0"
                                                    : "skipped: albedo has no alpha channel";
        std::chrono::steady_clock::time_point stamp = std::chrono::steady_clock::now();
        auto elapsedMs = [&stamp]()
        {
            std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
            double ms = std::chrono::duration<double, std::milli>(now - stamp).count();
            stamp = now;
            return ms;
        };

        if (DirectX::HasAlpha(image.GetMetadata().format) && mesh.LODs.size() > 0)
        {
            std::vector<uint8_t> alpha;
            if (!ExtractBakeMipAlpha(image, alpha, bakeWidth, bakeHeight))
            {
                // no sidecar: a decode failure is not a "checked, nothing to gain" answer
                IOs::Log("OMM bake: failed to decode the albedo alpha -> {}", meshPath.c_str());
                return;
            }
            image.Release(); // the one mip we bake against is extracted, drop the source pixels
            prepMs = elapsedMs();
            estimatedWorkload = EstimateWorkload(mesh, bakeWidth, bakeHeight);

            omm::BakerCreationDesc bakerDesc;
            bakerDesc.type = omm::BakerType::CPU;
            omm::Baker baker = 0;
            if (omm::CreateBaker(bakerDesc, &baker) != omm::Result::SUCCESS)
                return;

            omm::Cpu::TextureMipDesc mipDesc;
            mipDesc.width = bakeWidth;
            mipDesc.height = bakeHeight;
            mipDesc.rowPitch = bakeWidth;
            mipDesc.textureData = alpha.data();

            omm::Cpu::TextureDesc texDesc;
            texDesc.format = omm::Cpu::TextureFormat::UNORM8;
            texDesc.mips = &mipDesc;
            texDesc.mipCount = 1;
            texDesc.alphaCutoff = 0.5f;
            outcome = "the baker failed";
            omm::Cpu::Texture bakeTexture = 0;
            if (omm::Cpu::CreateTexture(baker, texDesc, &bakeTexture) == omm::Result::SUCCESS)
            {
                omm::Cpu::BakeInputDesc input;
                input.bakeFlags = omm::Cpu::BakeFlags::EnableInternalThreads;
                input.texture = bakeTexture;
                // must match the runtime any-hit sampling: samplerLinear = s0 = linear, WRAP
                input.runtimeSamplerDesc = { omm::TextureAddressMode::Wrap, omm::TextureFilterMode::Linear, 0 };
                input.alphaMode = omm::AlphaMode::Test;
                input.texCoordFormat = omm::TexCoordFormat::UV32_FLOAT;
                input.texCoords = (const uint8_t*)mesh.vertices.data() + offsetof(VertexPacked, u);
                input.texCoordStrideInBytes = sizeof(VertexPacked);
                input.indexFormat = omm::IndexFormat::UINT_32;
                input.indexBuffer = mesh.LODs[0].indices.data();
                input.indexCount = (uint32_t)mesh.LODs[0].indices.size();
                input.alphaCutoff = 0.5f; // must match the any-hit alpha test
                input.format = omm::Format::OC1_4_State;
                input.maxSubdivisionLevel = maxSubdivisionLevel;
                input.dynamicSubdivisionScale = dynamicSubdivisionScale;
                // budgets: left at the SDK's unbounded defaults a mesh whose UVs tile a 4k albedo
                // can bake for minutes
                input.maxWorkloadSize = maxWorkloadSize;
                input.maxArrayDataSize = maxArrayDataSize;
                input.rejectionThreshold = rejectionThreshold;

                omm::Cpu::BakeResult result = 0;
                omm::Result bakeStatus = omm::Cpu::Bake(baker, input, &result);
                bakeMs = elapsedMs();
                if (bakeStatus == omm::Result::SUCCESS)
                {
                    const omm::Cpu::BakeResultDesc* res = nullptr;
                    omm::Cpu::GetBakeResultDesc(result, &res);
                    if (res != nullptr && res->arrayDataSize > 0 && res->descArrayCount > 0 && res->indexCount > 0)
                    {
                        ommData.indexFormat = res->indexFormat == omm::IndexFormat::UINT_16 ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT;
                        uint indexStride = res->indexFormat == omm::IndexFormat::UINT_16 ? 2 : 4;
                        ommData.indices.assign((uint8_t*)res->indexBuffer, (uint8_t*)res->indexBuffer + (size_t)res->indexCount * indexStride);
                        static_assert(sizeof(omm::Cpu::OpacityMicromapDesc) == sizeof(D3D12_RAYTRACING_OPACITY_MICROMAP_DESC), "OMM SDK desc must alias the D3D12 desc");
                        ommData.descs.assign((D3D12_RAYTRACING_OPACITY_MICROMAP_DESC*)res->descArray, (D3D12_RAYTRACING_OPACITY_MICROMAP_DESC*)res->descArray + res->descArrayCount);
                        ommData.histogram.resize(res->descArrayHistogramCount);
                        for (uint h = 0; h < res->descArrayHistogramCount; h++)
                        {
                            ommData.histogram[h].Count = res->descArrayHistogram[h].count;
                            ommData.histogram[h].SubdivisionLevel = res->descArrayHistogram[h].subdivisionLevel;
                            ommData.histogram[h].Format = (D3D12_RAYTRACING_OPACITY_MICROMAP_FORMAT)res->descArrayHistogram[h].format;
                        }
                        ommData.arrayData.assign((uint8_t*)res->arrayData, (uint8_t*)res->arrayData + res->arrayDataSize);
                    }
                    outcome = ommData.IsValid() ? "baked" : "nothing to gain (alpha is uniform)";
                    omm::Cpu::DestroyBakeResult(result);
                }
                else if (bakeStatus == omm::Result::WORKLOAD_TOO_BIG)
                    outcome = "skipped: over the workload budget";
                omm::Cpu::DestroyTexture(baker, bakeTexture);
            }
            omm::DestroyBaker(baker);
        }

        MeshLoader::WriteOMM(meshPath, ommData);

        // one greppable line per bake, to calibrate maxWorkloadSize on real imports
        IOs::Log("OMM bake: {} | tris={} tex={}x{} (src {}x{}) estWorkload={} budget={} prep={:.1f}ms bake={:.1f}ms micromaps={} arrayData={}KB -> {}",
            outcome,
            mesh.LODs.size() > 0 ? mesh.LODs[0].indices.size() / 3 : 0,
            bakeWidth, bakeHeight, sourceWidth, sourceHeight,
            estimatedWorkload, maxWorkloadSize,
            prepMs, bakeMs,
            ommData.descs.size(), ommData.arrayData.size() / 1024,
            meshPath.c_str());
    }
}
class SceneLoader
{
    AssetCatalog& catalog;
    MeshLoader& meshLoader;
    TextureLoader& textureLoader;
public:
    SceneLoader(AssetCatalog& catalog, MeshLoader& meshLoader, TextureLoader& textureLoader)
        : catalog(catalog), meshLoader(meshLoader), textureLoader(textureLoader) {}
private:
    std::vector<World::Entity> meshIndexToEntity;
    std::vector<World::Entity> matIndexToEntity;
    std::vector<World::Entity> animationIndexToEntity;
    std::vector<World::Entity> skeletonIndexToEntity;
    std::vector<World::Entity> textureToEntity;

    uint meshCount = 2; // std mesh(containing lods) + rtmesh

public:
    void On()
    {
    }

    void Off()
    {
    }

    // Returns the entity made for the file's root node (entityInvalid if the import failed).
    World::Entity Load(String path)
    {
        ZoneScoped;

        IOs::Log("Loading : {}", path.c_str());

        Assimp::Importer importer;
        importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, true);
        importer.SetPropertyBool(AI_CONFIG_FBX_CONVERT_TO_M, true);
        const aiScene* _scene = importer.ReadFile(path,
            0x0
            // for DX
            | aiProcess_MakeLeftHanded
            | aiProcess_FlipWindingOrder
            | aiProcess_FlipUVs

            //| aiProcess_CalcTangentSpace
            //| aiProcess_FixInfacingNormals
            //| aiProcess_GenSmoothNormals
            //| aiProcess_GenNormals
            | aiProcess_Triangulate
            // Without it every triangle owns 3 unique vertices (triangle soup): a meshlet then fits only
            // max_vertices / 3 = 21 triangles instead of max_triangles, and meshopt_simplify can't
            // collapse anything (every edge is a border), so all LODs came out ~identical to LOD0.
            // Vertices differing in any attribute stay separate; meshopt_simplify handles those
            // position-coincident seams itself.
            | aiProcess_JoinIdenticalVertices
            //| aiProcess_SortByPType
            //| aiProcess_FindInvalidData
            | aiProcess_FindInstances
            | aiProcess_GlobalScale
            //| aiProcess_GenBoundingBoxes
            //| aiProcess_RemoveRedundantMaterials
            //| aiProcess_OptimizeGraph // <- ca fuck les mesh en bakant la matrice dans les vertex pos non ?
            //| aiProcess_OptimizeMeshes

            //| aiProcess_PopulateArmatureData
            //| aiProcess_LimitBoneWeights
            //| aiProcess_Debone
        );

        if (!_scene)
        {
            IOs::Log("  import failed: {}", importer.GetErrorString());
            return entityInvalid;
        }

        ai_real unitSize(0.0);
        _scene->mMetaData->Get("UnitScaleFactor", unitSize);
        if (unitSize == 0)
            _scene->mMetaData->Get("OriginalUnitScaleFactor", unitSize);

        if (unitSize != 0)
        {
            unitSize = 1 / unitSize;
            _scene->mRootNode->mTransformation *= aiMatrix4x4(unitSize, 0, 0, 0,
                0, unitSize, 0, 0,
                0, 0, unitSize, 0,
                0, 0, 0, 1);
        }
        IOs::Log("  File unit scale : {}", unitSize);

        CreateAnimations(_scene);
        CreateMeshes(_scene);
        CreateMaterials(_scene);
        World::Entity root = CreateEntities(_scene, _scene->mRootNode);
        CreateLights(_scene);
        CreateCameras(_scene);

        meshIndexToEntity.clear();
        matIndexToEntity.clear();
        animationIndexToEntity.clear();
        skeletonIndexToEntity.clear();
        textureToEntity.clear();
        nodeToEntity.clear();

        world.StructureChanged();
        return root;
    }

    // entity created for each mesh-less node of the scene being imported (cleared per import)
    std::unordered_map<const aiNode*, World::Entity> nodeToEntity;

    World::Entity CreateEntities(const aiScene* _scene, aiNode* node, World::Entity parentEntity = entityInvalid)
    {
        ZoneScoped;

        //need to transpose matrices ?
        aiVector3D _pos;
        aiQuaternion _rot;
        aiVector3D _scale;
        node->mTransformation.Decompose(_scale, _rot, _pos);

        float3 pos;
        quaternion rot;
        float3 scale;

        pos.x = _pos.x;
        pos.y = _pos.y;
        pos.z = _pos.z;

        rot.x = _rot.x;
        rot.y = _rot.y;
        rot.z = _rot.z;
        rot.w = _rot.w;

        scale.x = _scale.x;
        scale.y = _scale.y;
        scale.z = _scale.z;

        World::Entity ent;
        Components::Mask mask = (Components::Transform::mask | Components::WorldMatrix::mask | Components::Name::mask);
        if (parentEntity != entityInvalid)
            mask |= Components::Parent::mask;
        if (node->mNumMeshes == 0)
        {
            ent.Make(mask);

            auto& name = ent.Get<Components::Name>();
            strcpy_s(name.name, 256, node->mName.C_Str());

            auto& transform = ent.Get<Components::Transform>();
            transform.position = pos;
            transform.rotation = rot;
            transform.scale = scale;

            if (parentEntity != entityInvalid)
            {
                auto& parent = ent.Get<Components::Parent>();
                parent.entity.Set(parentEntity);
            }
            nodeToEntity[node] = ent;   // lights / cameras attach to their own node's entity
        }
        else
        {
            mask |= Components::Instance::mask;

            // if node has meshes, create a new scene object for it
            for (unsigned int i = 0; i < node->mNumMeshes; i++)
            {
                ent.Make(mask);

                auto& name = ent.Get<Components::Name>();
                strcpy_s(name.name, 256, node->mName.C_Str());

                auto& transform = ent.Get<Components::Transform>();
                transform.position = pos;
                transform.rotation = rot;
                transform.scale = scale;

                if (parentEntity != entityInvalid)
                {
                    auto& parent = ent.Get<Components::Parent>();
                    parent.entity.Set(parentEntity);
                }

                auto& instance = ent.Get<Components::Instance>();
                instance.mesh = Components::Handle<Components::Mesh>{ meshIndexToEntity[node->mMeshes[i] * meshCount + 0] };
                instance.meshRT = Components::Handle<Components::Mesh>{ meshIndexToEntity[node->mMeshes[i] * meshCount + 1] };
                instance.material = Components::Handle<Components::Material>{ matIndexToEntity[_scene->mMeshes[node->mMeshes[i]]->mMaterialIndex] };
                instance.boundingSphereOverride = float4(0); // no override: use the mesh-derived sphere
            }
        }

        for (unsigned int i = 0; i < node->mNumChildren; i++)
        {
            CreateEntities(_scene, node->mChildren[i], ent);
        }

        return ent;
    }

    void CreateMeshes(const aiScene* _scene)
    {
        ZoneScoped;
        IOs::Log("  meshes : {}", _scene->mNumMeshes);
        for (unsigned int i = 0; i < _scene->mNumMeshes; i++)
        {
            auto m = _scene->mMeshes[i];
            //IOs::Log("    {} {}", m->mName.C_Str(), i);
            {
                MeshLoader::MeshOriginal originalMesh;
                float3 minBB = float3(FLT_MAX);
                float3 maxBB = float3(-FLT_MAX);

                originalMesh.vertices.resize(m->mNumVertices);
                for (unsigned int j = 0; j < m->mNumVertices; j++)
                {
                    Vertex& v = originalMesh.vertices[j];

                    v.px = m->mVertices[j].x;
                    v.py = m->mVertices[j].y;
                    v.pz = m->mVertices[j].z;

                    minBB.x = min(minBB.x, v.px);
                    minBB.y = min(minBB.y, v.py);
                    minBB.z = min(minBB.z, v.pz);

                    maxBB.x = max(maxBB.x, v.px);
                    maxBB.y = max(maxBB.y, v.py);
                    maxBB.z = max(maxBB.z, v.pz);

                    if (m->HasNormals())
                    {
                        v.nx = m->mNormals[j].x;
                        v.ny = m->mNormals[j].y;
                        v.nz = m->mNormals[j].z;
                    }
                    if (m->HasTextureCoords(0))
                    {
                        v.u = m->mTextureCoords[0][j].x;
                        v.v = m->mTextureCoords[0][j].y;
                    }
                    if (m->HasTextureCoords(1))
                    {
                        v.u1 = m->mTextureCoords[1][j].x;
                        v.v1 = m->mTextureCoords[1][j].y;
                    }
                    if (m->HasTangentsAndBitangents())
                    {
                        v.tx = m->mTangents[j].x;
                        v.ty = m->mTangents[j].y;
                        v.tz = m->mTangents[j].z;
                        v.bx = m->mBitangents[j].x;
                        v.by = m->mBitangents[j].y;
                        v.bz = m->mBitangents[j].z;
                    }
                }

                // pour le moment ca marche que pour du triangul� (le 3)
                originalMesh.indices.resize(m->mNumFaces * 3);
                unsigned int index = 0;
                for (unsigned int j = 0; j < m->mNumFaces; j++)
                {
                    for (unsigned int k = 0; k < m->mFaces[j].mNumIndices; k++)
                    {
                        originalMesh.indices[index] = m->mFaces[j].mIndices[k];
                        index++;
                    }
                }

                float3 center = (minBB + maxBB) * 0.5f;
                float radius = length(minBB - maxBB) * 0.5f;
                originalMesh.boundingSphere = float4(center, radius);

                assetID id = assetID::Invalid;
                assetID idRT = assetID::Invalid;
                if (originalMesh.indices.size() != 0)
                {
                    MeshData mesh = meshLoader.Process(originalMesh, 0, 3);
                    id = meshLoader.Write(mesh, std::format("{}{}", m->mName.C_Str(), i));

                    MeshData meshRT = meshLoader.Process(originalMesh, 2, 2);
                    idRT = meshLoader.Write(meshRT, std::format("{}{}_RTMesh", m->mName.C_Str(), i));

                    BakeOMM(_scene, m, mesh, id);
                }
                World::Entity ent;
                ent.Make(Components::Mesh::mask);
                ent.Get<Components::Mesh>().id = id;

                meshIndexToEntity.push_back(ent);


                World::Entity entRT;
                entRT.Make(Components::Mesh::mask);
                entRT.Get<Components::Mesh>().id = idRT;

                meshIndexToEntity.push_back(entRT);
            }
        }
    }

    // Resolves the material's albedo the same way CreateOrLoadTexture does (extension retries,
    // Unity .srgb case) and loads the source image. texNameOut is the final name whose
    // std::hash matches Components::Texture.id.hash for the DISABLE_OMMS mismatch check.
    bool LoadAlbedoImageForOMM(aiMaterial* m, String& texNameOut, DirectX::ScratchImage& imageOut)
    {
        ZoneScoped;
        aiString aitexName("");
        if (m->GetTextureCount(aiTextureType_BASE_COLOR))
            m->GetTexture(aiTextureType_BASE_COLOR, 0, &aitexName);
        else if (m->GetTextureCount(aiTextureType_DIFFUSE))
            m->GetTexture(aiTextureType_DIFFUSE, 0, &aitexName);

        String texName(aitexName.C_Str());
        if (texName.size() == 0)
            return false;

        int extensionTested = 0;
        String exts[] = { "jpg", "jpeg", "tif", "png" };
        while (true)
        {
            String originalPath = catalog.FindInImportPath(texName);
            if (originalPath.size() > 0 && LoadImageFromDisk(originalPath, imageOut))
            {
                texNameOut = texName;
                return true;
            }
            if (extensionTested >= _countof(exts))
                return false;
            size_t unityStuff = texName.find(".srgb");
            if (unityStuff != std::string::npos)
                texName = texName.substr(0, unityStuff + 1);
            else
                texName = texName.substr(0, (uint)texName.find_last_of('.') + 1);
            texName += exts[extensionTested];
            extensionTested++;
        }
    }

    // Import-time OMM bake, for sources whose materials reference their albedo directly.
    // Sources with in-engine assigned textures (no texture in the file) are handled by the
    // runtime OMMBaker instead, which sees the live world's mesh<->material pairing.
    void BakeOMM(const aiScene* _scene, aiMesh* m, MeshData& mesh, assetID meshId)
    {
        ZoneScoped;
        aiMaterial* mat = _scene->mMaterials[m->mMaterialIndex];

        // cutout determination: the legacy opacity keys OR the glTF alphaMode. assimp maps
        // glTF alphaMode only to AI_MATKEY_GLTF_ALPHAMODE; AI_MATKEY_OPACITY is just
        // baseColorFactor.a, which stays 1 for MASK foliage.
        float opacity = 1.0f;
        mat->Get(AI_MATKEY_OPACITY, opacity);
        float transparency = 0.0f;
        mat->Get(AI_MATKEY_TRANSPARENCYFACTOR, transparency);
        aiString alphaMode("");
        mat->Get(AI_MATKEY_GLTF_ALPHAMODE, alphaMode);
        bool alphaTested = strcmp(alphaMode.C_Str(), "MASK") == 0 || strcmp(alphaMode.C_Str(), "BLEND") == 0;
        if (opacity * (1.0f - transparency) >= 0.99f && !alphaTested)
            return;

        String texName;
        DirectX::ScratchImage image;
        if (!LoadAlbedoImageForOMM(mat, texName, image))
            return;

        String meshPath = std::format("{}{}.mesh", catalog.assetsPath.c_str(), meshId.hash);
        OMMBake::BakeAndWrite(std::move(image), std::hash<std::string>{}(texName), mesh, meshPath);
    }

    Components::Handle<Components::Texture> CreateOrLoadTexture(aiMaterial* m, int channelCount, aiTextureType channels...)
    {
        ZoneScoped;
        va_list args;
        va_start(args, channels);

        int tests = 0;
        aiString aitexName("");
        aiTextureType usedType = aiTextureType_NONE;
        while (aitexName.length == 0 && tests < channelCount)
        {
            aiTextureType t = static_cast<aiTextureType>(va_arg(args, int));
            if (m->GetTextureCount(t))
            {
                m->GetTexture(t, 0, &aitexName);
                usedType = t;
            }
            tests++;
        }

        String texName(aitexName.C_Str());
        const String requested = texName;
        assetID id = assetID::Invalid;

        // Embedded textures (glb / fbx) are referenced as "*<index>": SeeD only loads image files
        // from the import path, so try the file name the exporter recorded for that image.
        if (texName.size() > 0 && texName[0] == '*')
        {
            const aiTexture* emb = materialScene ? materialScene->GetEmbeddedTexture(texName.c_str()) : nullptr;
            String embName = emb ? String(emb->mFilename.C_Str()) : String("");
            if (embName.size() > 0)
            {
                if (embName.find('.') == std::string::npos)
                    embName += emb->achFormatHint[0] ? String(".") + String(emb->achFormatHint) : String(".png");
                IOs::Log("  material '{}': {} texture is embedded ({}, original file '{}'): embedded images are "
                         "not loaded, looking for '{}' in the import path instead",
                         m->GetName().C_Str(), aiTextureTypeToString(usedType), texName.c_str(),
                         emb->mFilename.C_Str(), embName.c_str());
                texName = embName;
            }
            else
            {
                IOs::Log("  material '{}': {} texture is embedded ({}) with no file name: embedded images are not "
                         "loaded, export the textures as separate files", m->GetName().C_Str(),
                         aiTextureTypeToString(usedType), texName.c_str());
                texName = "";
            }
        }

        World::Entity ent{ entityInvalid };
        if (texName.size() > 0)
        {
            int extensionTested = 0;
            String exts[] = { "jpg", "jpeg", "tif", "png"};
            while (id == assetID::Invalid)
            {
                // if the texture is found id should stay the same
                // if not it will be assetID::invalid
                id = textureLoader.IsCached(texName);
                if(id == assetID::Invalid)
                    id = textureLoader.Write(texName, extensionTested == 0);

                if (id != assetID::Invalid)
                {
                    ent.Make(Components::Texture::mask | Components::Name::mask);

                    auto& name = ent.Get<Components::Name>();
                    strcpy_s(name.name, 256, texName.c_str());

                    ent.Get<Components::Texture>().id = id;
                    break;
                }
                else if (extensionTested < _countof(exts))
                {
                    size_t unityStuff = texName.find(".srgb");
                    if (unityStuff != std::string::npos) // special unity case
                    {
                        texName = texName.substr(0, unityStuff + 1);
                        texName += exts[extensionTested];
                        extensionTested++;
                    }
                    else
                    {
                        uint extStart = (uint)texName.find_last_of('.');
                        texName = texName.substr(0, extStart + 1);
                        texName += exts[extensionTested];
                        extensionTested++;
                    }
                }
                else
                {
                    break;
                }
            }
            if(id == assetID::Invalid)
                IOs::Log("  material '{}': failed to load {} texture '{}' (also tried .jpg .jpeg .tif .png)",
                         m->GetName().C_Str(), aiTextureTypeToString(usedType), requested.c_str());
        }
        else
        {
            id = assetID::Invalid;
        }
        
        textureToEntity.push_back(ent);

        return Components::Handle<Components::Texture> {ent};

        va_end(args);
    }

    const aiScene* materialScene = nullptr;     // for embedded-texture diagnostics in CreateOrLoadTexture

    void CreateMaterials(const aiScene* _scene)
    {
        ZoneScoped;
        materialScene = _scene;

        // Registered locally (mirrors the single-entity registration this used to be); the shader
        // routing decision (which of these two a given material points at) now happens after the
        // cutout parameter is computed below, since the new generic multi-shader GBuffer draw
        // buckets by Material::shader rather than by the cutout parameter at cull time.
        World::Entity shader;
        shader.Make(Components::Shader::mask);
        auto& shaderCmp = shader.Get<Components::Shader>();
        shaderCmp.id = catalog.Add("src\\Shaders\\mesh.hlsl|DefaultG", "src\\Shaders\\mesh.hlsl|DefaultG");
        strcpy_s(shaderCmp.path, ECS_SHADER_PATH, "src\\Shaders\\mesh.hlsl|DefaultG");

        World::Entity shaderCutout;
        shaderCutout.Make(Components::Shader::mask);
        auto& shaderCutoutCmp = shaderCutout.Get<Components::Shader>();
        shaderCutoutCmp.id = catalog.Add("src\\Shaders\\mesh.hlsl|DefaultGCutout", "src\\Shaders\\mesh.hlsl|DefaultGCutout");
        strcpy_s(shaderCutoutCmp.path, ECS_SHADER_PATH, "src\\Shaders\\mesh.hlsl|DefaultGCutout");

        // Blender's FBX exporter stores the Principled BSDF's Metallic in the Phong "ReflectionFactor", which assimp
        // hands over as AI_MATKEY_REFLECTIVITY (it only makes AI_MATKEY_METALLIC_FACTOR from Maya's PBR props). For
        // files Blender wrote, that IS the metalness; other tools' ReflectionFactor stays a Phong value.
        bool fromBlender = false;
        if (_scene->mMetaData)
        {
            aiString gen;
            if (_scene->mMetaData->Get("SourceAsset_Generator", gen) || _scene->mMetaData->Get("Original_ApplicationName", gen))
                fromBlender = strstr(gen.C_Str(), "Blender") != nullptr;
        }
        IOs::Log("  materials : {} (writer {})", _scene->mNumMaterials, fromBlender ? "Blender: metalness from ReflectionFactor" : "other");
        for (unsigned int i = 0; i < _scene->mNumMaterials; i++)
        {
            std::cout << ".";
            auto m = _scene->mMaterials[i];
            World::Entity ent;
            ent.Make(Components::Material::mask | Components::Name::mask);

            auto& name = ent.Get<Components::Name>();
            strcpy_s(name.name, 256, m->GetName().C_Str());

            auto& newMat = ent.Get<Components::Material>();

            // glTF metallic-roughness (+ KHR_materials_*) -> OpenPBR, after the mapping of the
            // OpenPBR spec's appendix / Khronos' glTF interop notes. FBX & co. go through the same
            // assimp keys, their legacy Phong values falling back where the PBR key is missing.
            newMat.baseColorTexture = CreateOrLoadTexture(m, 2, aiTextureType_BASE_COLOR, aiTextureType_DIFFUSE);
            newMat.specularRoughnessTexture = CreateOrLoadTexture(m, 2, aiTextureType_DIFFUSE_ROUGHNESS, aiTextureType_SHININESS);
            newMat.baseMetalnessTexture = CreateOrLoadTexture(m, 2, aiTextureType_METALNESS, aiTextureType_SPECULAR);
            newMat.normalTexture = CreateOrLoadTexture(m, 3, aiTextureType_NORMAL_CAMERA, aiTextureType_NORMALS, aiTextureType_HEIGHT);
            newMat.emissionTexture = CreateOrLoadTexture(m, 2, aiTextureType_EMISSION_COLOR, aiTextureType_EMISSIVE);

            // base
            aiColor4D baseColor(1, 1, 1, 1);
            if (m->Get(AI_MATKEY_BASE_COLOR, baseColor) != AI_SUCCESS)
                m->Get(AI_MATKEY_COLOR_DIFFUSE, baseColor);
            newMat.baseColor = float3(baseColor.r, baseColor.g, baseColor.b);

            // Textures multiply their factor: a format without a metallic factor (FBX) but with a
            // metalness map means "the map decides", i.e. factor 1.
            float metalness = newMat.baseMetalnessTexture.IsValid() ? 1.0f : 0.0f;
            if (m->Get(AI_MATKEY_METALLIC_FACTOR, metalness) != AI_SUCCESS && fromBlender)
                m->Get(AI_MATKEY_REFLECTIVITY, metalness);   // Blender's FBX writes Principled Metallic as ReflectionFactor
            newMat.baseMetalness = metalness;

            // specular
            float roughness = 1.0f;
            if (m->Get(AI_MATKEY_ROUGHNESS_FACTOR, roughness) != AI_SUCCESS)
            {
                float shininess = 0.0f;
                if (m->Get(AI_MATKEY_SHININESS, shininess) == AI_SUCCESS && shininess > 0.0f)
                    roughness = 1.0f - sqrtf(shininess / 1024.0f); // perceptual remap
            }
            newMat.specularRoughness = roughness;
            m->Get(AI_MATKEY_ANISOTROPY_FACTOR, newMat.specularRoughnessAnisotropy); // KHR_materials_anisotropy
            m->Get(AI_MATKEY_REFRACTI, newMat.specularIor);                           // KHR_materials_ior
            if (newMat.specularIor < 1.0f) newMat.specularIor = 1.5f;                // FBX writes 0/1 for "unset"
            m->Get(AI_MATKEY_SPECULAR_FACTOR, newMat.specularWeight);                 // KHR_materials_specular

            // coat (KHR_materials_clearcoat: its IOR is fixed at 1.5, the coat is untinted). glTF's
            // layering has no darkening of the base by light trapped under the coat, and neither has
            // Blender's (5.4 Principled = OpenPBR, coat_darkening left out): match the authoring side.
            m->Get(AI_MATKEY_CLEARCOAT_FACTOR, newMat.coatWeight);
            m->Get(AI_MATKEY_CLEARCOAT_ROUGHNESS_FACTOR, newMat.coatRoughness);
            if (newMat.coatWeight > 0.0f)
                newMat.coatIor = 1.5f;
            newMat.coatDarkening = 0.0f;

            // fuzz (KHR_materials_sheen: the sheen colour carries the weight)
            aiColor4D sheenColor(0, 0, 0, 1);
            if (m->Get(AI_MATKEY_SHEEN_COLOR_FACTOR, sheenColor) == AI_SUCCESS)
            {
                float sheenMax = std::max(sheenColor.r, std::max(sheenColor.g, sheenColor.b));
                if (sheenMax > 0.0f)
                {
                    newMat.fuzzWeight = 1.0f;
                    newMat.fuzzColor = float3(sheenColor.r, sheenColor.g, sheenColor.b);
                    m->Get(AI_MATKEY_SHEEN_ROUGHNESS_FACTOR, newMat.fuzzRoughness);
                }
            }

            // transmission (KHR_materials_transmission + KHR_materials_volume). No volume
            // thickness means an infinitely thin surface. glTF (and Blender) tint the transmitted
            // light by the base colour, OpenPBR by transmission_color.
            m->Get(AI_MATKEY_TRANSMISSION_FACTOR, newMat.transmissionWeight);
            if (newMat.transmissionWeight > 0.0f)
            {
                newMat.transmissionColor = newMat.baseColor;
                float thickness = 0.0f;
                m->Get(AI_MATKEY_VOLUME_THICKNESS_FACTOR, thickness);
                newMat.geometryThinWalled = thickness <= 0.0f;
                float attenuationDistance = 0.0f;
                aiColor4D attenuationColor(1, 1, 1, 1);
                if (m->Get(AI_MATKEY_VOLUME_ATTENUATION_DISTANCE, attenuationDistance) == AI_SUCCESS && attenuationDistance > 0.0f && attenuationDistance < 1e30f
                    && m->Get(AI_MATKEY_VOLUME_ATTENUATION_COLOR, attenuationColor) == AI_SUCCESS)
                {
                    newMat.transmissionColor = newMat.baseColor * float3(attenuationColor.r, attenuationColor.g, attenuationColor.b);
                    newMat.transmissionDepth = attenuationDistance;
                }
            }

            // emission: glTF emissive * KHR_materials_emissive_strength is radiance in SeeD's
            // (Blender's) units, which OpenPBRNitsToRadiance (openpbr.hlsli) maps from 683 nits.
            aiColor4D emissive(0, 0, 0, 1);
            if (m->Get(AI_MATKEY_COLOR_EMISSIVE, emissive) == AI_SUCCESS && (emissive.r > 0.0f || emissive.g > 0.0f || emissive.b > 0.0f))
            {
                float emissiveStrength = 1.0f;
                m->Get(AI_MATKEY_EMISSIVE_INTENSITY, emissiveStrength);
                newMat.emissionColor = float3(emissive.r, emissive.g, emissive.b);
                newMat.emissionLuminance = 683.0f * emissiveStrength;
            }

            // geometry
            m->Get(AI_MATKEY_BUMPSCALING, newMat.normalScale);

            // Alpha test: AI_MATKEY_OPACITY 1 = opaque, 0 = transparent; AI_MATKEY_TRANSPARENCYFACTOR
            // is the inverse convention. Anything not opaque becomes a cutout at that threshold.
            float opacity = 1.0f;
            m->Get(AI_MATKEY_OPACITY, opacity);
            float transparency = 0.0f;
            m->Get(AI_MATKEY_TRANSPARENCYFACTOR, transparency);
            float effectiveOpacity = opacity * (1.0f - transparency);
            if (effectiveOpacity < 0.99f)
                newMat.alphaCutoff = effectiveOpacity;

            // Route to the cutout mesh shader so bucketing by Material::shader (the generic
            // multi-shader GBuffer draw) picks up the alpha-test PSO; alphaCutoff keeps its
            // threshold role in the cutout pixel shader regardless.
            newMat.shader = (newMat.alphaCutoff != 0.0f) ? Components::Handle<Components::Shader>{ shaderCutout } : Components::Handle<Components::Shader>{ shader };

            // Double-sided when the source says so, and for cutout materials (foliage cards are
            // usually single planes seen from both sides). Everything else is single-sided:
            // back-face culled and meshlet cone culled (culling.hlsl).
            int twoSided = 0;
            m->Get(AI_MATKEY_TWOSIDED, twoSided);
            newMat.doubleSided = twoSided != 0 || newMat.alphaCutoff != 0.0f;

            matIndexToEntity.push_back(ent);
        }
    }

    void CreateAnimations(const aiScene* _scene)
    {
        ZoneScoped;
    }

    // Reads one float out of a node's metadata, whatever numeric type it landed
    // as. glTF extras arrive as doubles (glTF2Importer.cpp ParseExtensions), but
    // other importers use float or int for the same thing.
    static bool NodeMetaFloat(const aiNode* node, const char* key, float& out)
    {
        if (node == nullptr || node->mMetaData == nullptr)
            return false;
        double d = 0.0;
        if (node->mMetaData->Get(key, d)) { out = (float)d; return true; }
        float f = 0.0f;
        if (node->mMetaData->Get(key, f)) { out = f; return true; }
        int32_t i = 0;
        if (node->mMetaData->Get(key, i)) { out = (float)i; return true; }
        return false;
    }

    void CreateLights(const aiScene* _scene)
    {
        // glTF carries photometric intensities, while SeeD stores Blender's own
        // radiometric units (see Tools/Calibration/README.md): a sun is
        // W/m^2 and a point light is watts of radiant power. The exporter's SPEC
        // conversion is sun lux = W/m^2 * 683 and point cd = W / (4*pi) * 683, so
        // invert exactly that. These are the same two constants Blender's own
        // glTF importer uses (io_scene_gltf2 imp/light.py).
        const float wattsToLumens = 683.0f;

        IOs::Log("  lights : {}", _scene->mNumLights);
        if (_scene->mNumLights == 0)
            IOs::Log("  (no lights in the file - from Blender's glTF exporter, tick Include > Data > "
                     "'Punctual Lights', it is off by default)");

        for (unsigned int i = 0; i < _scene->mNumLights; i++)
        {
            auto& l = _scene->mLights[i];

            // Attach to the entity made for this light's own node in this import (assimp names
            // the light after its node). A world-wide name search would pick an entity from an
            // earlier import of the same file.
            const aiNode* node = _scene->mRootNode->FindNode(l->mName);
            World::Entity ent{ entityInvalid };
            if (node != nullptr)
            {
                auto it = nodeToEntity.find(node);
                if (it != nodeToEntity.end())
                    ent = it->second;
            }
            if (!ent.IsValid())
            {
                IOs::Log("  light '{}' skipped: {}", l->mName.C_Str(), node == nullptr
                         ? "no node with that name in the file"
                         : "its node carries a mesh too (lights need their own empty node)");
                continue;
            }

            Components::Light light{};

            // assimp folds the light's intensity into its colour
            // (glTF2Importer.cpp: colorWithIntensity), so split it back out --
            // SeeD keeps a normalised colour and the magnitude in .w.
            float3 colour = float3(l->mColorDiffuse.r, l->mColorDiffuse.g, l->mColorDiffuse.b);
            float intensity = max(max(colour.x, colour.y), colour.z);
            if (intensity > 0.0f)
                colour = colour / intensity;
            else
            {
                colour = float3(1, 1, 1);
                intensity = 0.0f;
            }

            switch (l->mType)
            {
            case aiLightSourceType::aiLightSource_DIRECTIONAL:
                light.type = HLSL::LightType::Directional;
                intensity /= wattsToLumens;                           // lux -> W/m^2
                break;
            case aiLightSourceType::aiLightSource_SPOT:
                light.type = HLSL::LightType::Spot;
                intensity *= 4.0f * 3.14159265358979f / wattsToLumens; // cd -> W
                break;
            case aiLightSourceType::aiLightSource_POINT:
            default:
                light.type = HLSL::LightType::Point;
                intensity *= 4.0f * 3.14159265358979f / wattsToLumens; // cd -> W
                break;
            }

            light.color = float4(colour.x, colour.y, colour.z, intensity);

            // Physical size. glTF cannot express it, so render_reference.py smuggles
            // it through node extras; without them a light is a mathematical point.
            light.size = 0.0f;
            const char* sizeKey = (light.type == HLSL::LightType::Directional)
                ? "seed_angular_radius" : "seed_radius";
            NodeMetaFloat(node, sizeKey, light.size);

            // 0 means no range cutoff. assimp parks KHR_lights_punctual's optional
            // range on the node because aiLight has nowhere for it.
            light.range = 0.0f;
            NodeMetaFloat(node, "PBR_LightRange", light.range);

            // Radians, like every other angle that reaches the shader. The cone is
            // the outer one; SeeD has no separate inner cone yet.
            light.angle = (light.type == HLSL::LightType::Spot) ? l->mAngleOuterCone : 0.0f;

            light.castShadow = true;

            ent.Set(light);

            IOs::Log("  light '{}' type {} intensity {:.4f} colour {:.3f} {:.3f} {:.3f} size {:.5f} range {}",
                     l->mName.C_Str(), (uint)light.type, intensity,
                     (float)colour.x, (float)colour.y, (float)colour.z, light.size, light.range);
        }
    }

    void CreateCameras(const aiScene* _scene)
    {
        for (unsigned int i = 0; i < _scene->mNumCameras; i++)
        {
            aiCamera* cam = _scene->mCameras[i];

            World::Entity ent;
            ent.Find(cam->mName.C_Str());
            if (!ent.IsValid())
            {
                IOs::Log("  camera '{}' has no matching node, ignoring it", cam->mName.C_Str());
                continue;
            }

            Components::Camera camera{};
            // assimp keeps only a horizontal fov and the aspect (glTF2Importer.cpp),
            // while Components::Camera wants vertical degrees.
            float aspect = cam->mAspect > 0.0f ? cam->mAspect : (16.0f / 9.0f);
            float fovY = 2.0f * atanf(tanf(cam->mHorizontalFOV * 0.5f) / aspect);
            camera.fovY = fovY * (180.0f / 3.14159265358979f);
            camera.nearClip = cam->mClipPlaneNear > 0.0f ? cam->mClipPlaneNear : 0.02f;
            camera.farClip = cam->mClipPlaneFar > 0.0f ? cam->mClipPlaneFar : 8000.0f;
            ent.Set(camera);
            
            IOs::Log("  camera '{}' fovY {:.3f} deg, clip {} .. {}", cam->mName.C_Str(), camera.fovY, camera.nearClip, camera.farClip);
        }
    }
};



// Runtime OMM baker, for meshes whose alpha texture is paired with them in-engine, where the
// import-time bake can't see the pairing. Bakes on a worker thread and (re)writes the {hash}.omm
// sidecar, which MeshStorage::LoadBLAS picks up on the NEXT run (no live BLAS reload).
// No caller yet: the "bake OMM" button is gone, the baker is meant to decide on its own when an
// instance's mesh / alpha texture pairing needs a (re)bake.
class OMMBaker
{
public:
    AssetCatalog& catalog;
    MeshLoader& meshLoader;
    OMMBaker(AssetCatalog& catalog, MeshLoader& meshLoader) : catalog(catalog), meshLoader(meshLoader) {}


    void On()
    {
        // populate AssetLibrary's lazy import-file map now, on the main thread: afterwards
        // FindInImportPath is read-only and safe to call from the worker
        catalog.FindInImportPath("");
    }

    void Off()
    {
        stop = true;
        if (worker.joinable())
            worker.join();
    }

    // main thread: resolve everything that touches the world here, so the worker never reads
    // components
    void RequestBake(Components::Instance& instanceCmp)
    {
        if (!instanceCmp.mesh.IsValid() || !instanceCmp.material.IsValid())
            return;
        Components::Material& materialCmp = instanceCmp.material.Get();
        if (!materialCmp.baseColorTexture.IsValid())
        {
            IOs::Log("bake OMM: the material has no albedo texture");
            return;
        }
        assetID meshId = instanceCmp.mesh.Get().id;
        if (!catalog.map.contains(meshId))
        {
            IOs::Log("bake OMM: mesh is not in the asset library");
            return;
        }

        Request req;
        req.meshPath = catalog.GetPath(meshId);
        req.texName = World::Entity(materialCmp.baseColorTexture).Get<Components::Name>().name;
        IOs::Log("bake OMM: queued {} <- {}", req.meshPath.c_str(), req.texName.c_str());

        std::lock_guard<std::mutex> guard(lock);
        queue.push_back(req);
        if (!worker.joinable())
            worker = std::thread([this]() { Work(); });
    }

private:
    struct Request
    {
        String meshPath; // {hash}.mesh cache path
        String texName;  // texture name: FindInImportPath key, and its hash is Components::Texture.id.hash
    };

    void Work()
    {
        while (!stop)
        {
            Request req;
            bool has = false;
            {
                std::lock_guard<std::mutex> guard(lock);
                if (!queue.empty())
                {
                    req = queue.front();
                    queue.pop_front();
                    has = true;
                }
            }
            if (!has)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                continue;
            }

            String srcPath = catalog.FindInImportPath(req.texName);
            if (srcPath.size() == 0)
            {
                IOs::Log("bake OMM: source image not found for {}", req.texName.c_str());
                continue;
            }
            DirectX::ScratchImage image;
            if (!LoadImageFromDisk(srcPath, image))
            {
                IOs::Log("bake OMM: failed to load {}", srcPath.c_str());
                continue;
            }
            MeshData mesh = meshLoader.Read(req.meshPath);
            if (mesh.vertices.size() == 0 || mesh.LODs.size() == 0)
                continue;
            OMMBake::BakeAndWrite(std::move(image), std::hash<std::string>{}(req.texName), mesh, req.meshPath);
        }
    }

    std::thread worker;
    std::atomic<bool> stop = false;
    std::mutex lock;
    std::deque<Request> queue;
};



// DXC reflection numbers for one compiled shader stage.
struct ReflectionStats
{
    uint instrTotal = 0;
    uint instrFloat = 0;
    uint instrInt = 0;
    uint instrTex = 0;
    uint tempRegs = 0;
    uint3 threadGroup = uint3(0, 0, 0);
};

// Collects per-shader-pass compile results so they can be dumped to shaderStats.csv for the
// live "edit -> hot-reload -> profile" loop. The handshake the external optimizer relies on:
//   - reloadId : bumped every time a pass is (re)compiled, so a fresh result is unambiguous.
//   - status   : OK / COMPILE_ERROR (+ error text, same string DXC prints to the console).
// A pass groups all its stages (mesh+pixel, etc.); GPU timings live in the #PASSES section,
// keyed by render-pass zone name (see Profiler), written by WriteCsv().
struct ShaderStatsCollector
{

    struct Stage
    {
        String entry;
        String stage;          // ms_6_9 / ps_6_9 / cs_6_9 / vs_6_9 / lib_6_9
        ReflectionStats refl;
        uint dxilBytes = 0;
    };
    struct Pass
    {
        String file;
        String pass;
        uint reloadId = 0;
        bool compiledOk = true;
        String error;
        std::vector<Stage> stages;
    };

    std::mutex mtx;
    std::unordered_map<std::string, Pass> passes;   // key "file|pass"; element ptrs are stable across rehash
    static thread_local Pass* current;              // pass being compiled on the calling thread
    uint writeSeq = 0;

    float shaderStatsSecondsSinceReload = 0.0f;
    float shaderStatsCsvTimer = 0.0f;

    static std::string Key(const String& file, const String& pass)
    {
        return std::string(file.c_str()) + "|" + std::string(pass.c_str());
    }

    void BeginPass(const String& file, const String& pass)
    {
        std::lock_guard<std::mutex> g(mtx);
        Pass& p = passes[Key(file, pass)];
        p.file = file;
        p.pass = pass;
        p.reloadId++;
        p.compiledOk = true;
        p.error.clear();
        p.stages.clear();
        current = &p;
    }

    void RecordStage(const String& entry, const String& stage, const ReflectionStats& refl, uint dxilBytes)
    {
        std::lock_guard<std::mutex> g(mtx);
        if (current == nullptr) return;
        Stage s;
        s.entry = entry;
        s.stage = stage;
        s.refl = refl;
        s.dxilBytes = dxilBytes;
        current->stages.push_back(s);
    }

    void RecordError(const String& error)
    {
        std::lock_guard<std::mutex> g(mtx);
        if (current == nullptr) return;
        current->compiledOk = false;
        if (current->error.empty())
            current->error = error;
    }

    void EndPass(bool compiled)
    {
        std::lock_guard<std::mutex> g(mtx);
        if (current != nullptr && !compiled)
            current->compiledOk = false;
        current = nullptr;
    }

    static std::string CsvEscape(const std::string& in)
    {
        std::string out = "\"";
        for (char c : in)
        {
            if (c == '\r') continue;
            if (c == '\n') { out += " | "; continue; }
            if (c == '"') { out += "\"\""; continue; }
            out += c;
        }
        out += "\"";
        return out;
    }

    // Atomically (tmp + rename) writes both sections. secondsSinceReload lets the optimizer know
    // the GPU timings have settled on the new shader before trusting them.
    void WriteCsv(const char* path, float secondsSinceReload)
    {
        std::lock_guard<std::mutex> g(mtx);
        uint seq = ++writeSeq;
        std::string tmp = std::string(path) + ".tmp";
        std::ofstream f(tmp, std::ios::trunc);
        if (!f.is_open()) return;

        f << "writeSeq," << seq << ",secondsSinceReload," << secondsSinceReload << "\n";

        f << "#SHADERS\n";
        f << "file,pass,entry,stage,reloadId,status,instr_total,instr_float,instr_int,instr_tex,temp_regs,tg_x,tg_y,tg_z,dxil_bytes,error\n";
        for (auto& kv : passes)
        {
            Pass& p = kv.second;
            const char* status = p.compiledOk ? "OK" : "COMPILE_ERROR";
            std::string err = CsvEscape(std::string(p.error.c_str()));
            if (p.stages.empty())
            {
                f << p.file << "," << p.pass << ",,," << p.reloadId << "," << status
                  << ",,,,,,,,,," << err << "\n";
            }
            else
            {
                for (auto& s : p.stages)
                {
                    f << p.file << "," << p.pass << "," << s.entry << "," << s.stage << ","
                      << p.reloadId << "," << status << ","
                      << s.refl.instrTotal << "," << s.refl.instrFloat << "," << s.refl.instrInt << "," << s.refl.instrTex << ","
                      << s.refl.tempRegs << "," << s.refl.threadGroup.x << "," << s.refl.threadGroup.y << "," << s.refl.threadGroup.z << ","
                      << s.dxilBytes << "," << err << "\n";
                }
            }
        }

        f << "#PASSES\n";
        f << "zone,queue,gpu_ms_avg,gpu_ms_min,gpu_ms_max\n";
        const char* qn[3] = { "graphic", "compute", "copy" };
        for (uint q = 0; q < 3; q++)
        {
            for (auto& e : profiler.queueProfile[q].entries)
            {
                if (e.name == nullptr || e.name[0] == '\0') continue;
                double avg = 0, mn = 0, mx = 0;
                int n = 0;
                for (uint s = 0; s < Profiler::ProfileData::FilterSize; s++)
                {
                    double t = e.TimeSamples[s];
                    if (t > 0.0)
                    {
                        if (n == 0) { mn = t; mx = t; }
                        else { mn = std::min(mn, t); mx = std::max(mx, t); }
                        avg += t;
                        n++;
                    }
                }
                if (n > 0) avg /= n;
                f << e.name << "," << qn[q] << "," << avg << "," << mn << "," << mx << "\n";
            }
        }

        f.close();
        MoveFileExA(tmp.c_str(), path, MOVEFILE_REPLACE_EXISTING);
    }

    void Update(bool shadersReloaded)
    {
        // Live shader stats: when a shader hot-reloads, restart the GPU timing window so the
        // averages reflect the NEW shader, then periodically dump shaderStats.csv. The external
        // optimize loop watches each pass's reloadId (bumps on recompile) + secondsSinceReload.
        if (options.shaderStatsCsv)
        {
            float dt = engineTime.deltaSeconds;
            if (shadersReloaded)
            {
                shaderStatsSecondsSinceReload = 0.0f;
                profiler.ResetSamples();
            }
            else
            {
                shaderStatsSecondsSinceReload += dt;
            }
            shaderStatsCsvTimer += dt;
            if (shaderStatsCsvTimer >= 0.5f)
            {
                shaderStatsCsvTimer = 0.0f;
                WriteCsv("..\\shaderStats.csv", shaderStatsSecondsSinceReload);
            }
        }
    }
};
ShaderStatsCollector shaderStats;
thread_local ShaderStatsCollector::Pass* ShaderStatsCollector::current = nullptr;

class ShaderLoader
{
public :
    IDxcUtils* DxcUtils{};
    IDxcCompiler3* DxcCompiler{};

    void On()
    {
        ZoneScoped;
        HRESULT hr;
        hr = DxcCreateInstance(CLSID_DxcUtils, IID_PPV_ARGS(&DxcUtils));
        if (FAILED(hr)) GPU::PrintDeviceRemovedReason(hr);
        hr = DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&DxcCompiler));
        if (FAILED(hr)) GPU::PrintDeviceRemovedReason(hr);
    }

	void Off()
	{
		ZoneScoped;
		DxcUtils->Release();
		DxcCompiler->Release();
	}

    D3D12_SHADER_BYTECODE Compile(String file, String entry, String type, Shader* shader, std::vector<String>* defines)
    {
		ZoneScoped;
        bool compiled = false;

        auto wfile = Resolve(file).ToWString();
        auto includePath = shaderRoot.ToWString();
        auto entryName = std::wstring(entry.ToWString());
        // Profiles are declared as xx_6_9; compile with the highest model this GPU supports instead.
        // The device can report a model the bundled dxcompiler.dll doesn't know ("invalid profile"),
        // so the effective model is also capped by what DXC accepted; lowered on that error below.
        static int dxcShaderModel = 0x69;
        const String declaredType = type;
        int model = gpu.shaderModel < dxcShaderModel ? gpu.shaderModel : dxcShaderModel;
        if (type.size() > 3 && type.substr(type.size() - 3, 3) == "6_9" && model < 0x69)
            type = type.substr(0, type.size() - 3) + String(std::format("{}_{}", model >> 4, model & 0xF).c_str());
        auto typeName = std::wstring(type.ToWString());
        std::vector<std::wstring> wdefines;
        if (defines != nullptr)
        {
            for (auto& def : *defines)
            {
                wdefines.push_back(def.ToWString());
            }
        }

        //HRESULT hr;
        ID3DBlob* errorBuff = NULL; // a buffer holding the error data if any
        ID3DBlob* signature = NULL;

        D3D12_SHADER_BYTECODE shaderBytecode{};
        IDxcBlobEncoding* source = nullptr;
        DxcUtils->LoadFile(wfile.c_str(), nullptr, &source);
        DxcBuffer Source;
        Source.Ptr = source->GetBufferPointer();
        Source.Size = source->GetBufferSize();
        Source.Encoding = DXC_CP_ACP;

        // Create default include handler.
        IDxcIncludeHandler* pIncludeHandler;
        DxcUtils->CreateDefaultIncludeHandler(&pIncludeHandler);
        IDxcBlob* pincludes = nullptr;
        pIncludeHandler->LoadSource(wfile.c_str(), &pincludes);

        std::vector<LPCWSTR> vArgs;
        // Positional filename arg: without this, DXC has no real source name to embed in debug
        // info / PDB, so every compiled shader's errors (GBV, debug-layer, breadcrumbs) report a
        // generic placeholder filename instead of the actual .hlsl file -- makes every line number
        // in a GPU-based-validation message ambiguous about which file/include it's really in.
        vArgs.push_back(wfile.c_str());
        vArgs.push_back(L"-I");
        vArgs.push_back(includePath.c_str());
        vArgs.push_back(L"-E");
        vArgs.push_back(entryName.c_str());
        vArgs.push_back(L"-T");
        vArgs.push_back(typeName.c_str());
        vArgs.push_back(L"-rootsig-define");
        vArgs.push_back(L"SeeDRootSignature");
        vArgs.push_back(L"-enable-16bit-types");
        if (shader != nullptr && shader->type == Shader::Type::Raytracing)
        {
            vArgs.push_back(L"-enable-payload-qualifiers");
            vArgs.push_back(L"-D");
            vArgs.push_back(L"RAY_DISPATCH");
        }
        for (auto& def : wdefines)
        {
            vArgs.push_back(L"-D");
            vArgs.push_back(def.c_str());
        }
        // SER (dx::HitObject / dx::MaybeReorderThread) only exists from SM 6.9.
        bool serSupported = type.size() > 3 && type.substr(type.size() - 3, 3) == "6_9";
        vArgs.push_back(L"-D");
        vArgs.push_back(serSupported ? L"SER_SUPPORTED=1" : L"SER_SUPPORTED=0");
#ifdef _DEBUG
        vArgs.push_back(L"-Zi");
        vArgs.push_back(L"-Zss");
        vArgs.push_back(L"-Qembed_debug");
        vArgs.push_back(DXC_ARG_DEBUG);
        vArgs.push_back(DXC_ARG_SKIP_OPTIMIZATIONS);
        //vArgs.push_back(L"--hlsl-dxil-pix-shader-access-instrumentation");
#else
        vArgs.push_back(DXC_ARG_OPTIMIZATION_LEVEL3);
        vArgs.push_back(L"-Zi");
        vArgs.push_back(L"-Qembed_debug");
        //vArgs.push_back(L"-Qstrip_debug");
        //vArgs.push_back(L"-Qstrip_reflect");
        //vArgs.push_back(L"-remove-unused-functions");
        //vArgs.push_back(L"-remove-unused-globals");
        //vArgs.push_back(L"-no-warnings");
#endif
        //vArgs.push_back(DXC_ARG_ALL_RESOURCES_BOUND);

        // Compile it with specified arguments.
        IDxcResult* pResults;
        DxcCompiler->Compile( &Source, vArgs.data(), (UINT32)vArgs.size(), pIncludeHandler, IID_PPV_ARGS(&pResults));

        // Print errors if present.
        IDxcBlobUtf8* pErrors = nullptr;
        pResults->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&pErrors), nullptr);
        if (pErrors != nullptr && pErrors->GetStringLength() != 0)
        {
            std::string errorMsg = std::string((char*)pErrors->GetStringPointer());
            if (errorMsg.find("invalid profile") != std::string::npos && model > 0x60)
            {
                // DXC too old for this model: step down and retry with the original profile.
                dxcShaderModel = model - 1;
                IOs::Log("DXC rejected profile {}, retrying with shader model {}_{}", type.c_str(), dxcShaderModel >> 4, dxcShaderModel & 0xF);
                return Compile(file, entry, declaredType, shader, defines);
            }
            IOs::Log("---------------------- {} COMPILE FAILED -------------------", file.c_str());
            IOs::Log(errorMsg);
            shaderStats.RecordError(errorMsg);
            return D3D12_SHADER_BYTECODE{};
        }
        // Quit if the compilation failed.
        HRESULT hrStatus;
        pResults->GetStatus(&hrStatus);
        if (!SUCCEEDED(hrStatus))
        {
            shaderStats.RecordError("compile failed (no error blob)");
            return D3D12_SHADER_BYTECODE{};
        }

        shaderBytecode = CreateShaderByteCode(shader, pResults);

        if (shader != nullptr)
        {
            CreateRootSignature(shader, pResults);
            // a non-RT device can't create RT state objects nor DispatchRays command signatures: the
            // library still compiles (shader stats, errors), it is just never bound (albedo fallback)
            if (shader->type != Shader::Type::Raytracing || gpu.features.raytracing)
            {
                CreateCommandSignature(shader);
                CreateRTShaderLibrary(shader, pResults);
            }
        }

        ReflectionStats refl{};
        if (type.substr(0, 4) == "lib_")
            LibraryReflection(pResults, &refl);
        else
            ShaderReflection(pResults, shader, &refl);
        shaderStats.RecordStage(entry, type, refl, (uint)shaderBytecode.BytecodeLength);

#if 0
        // Save pdb.
        IDxcBlob* pPDB = nullptr;
        IDxcBlobUtf16* pPDBName = nullptr;
        pResults->GetOutput(DXC_OUT_PDB, IID_PPV_ARGS(&pPDB), &pPDBName);
        {
            FILE* fp = NULL;
            _wfopen_s(&fp, pPDBName->GetStringPointer(), L"wb");
            fwrite(pPDB->GetBufferPointer(), pPDB->GetBufferSize(), 1, fp);
            fclose(fp);
        }
#endif

        return shaderBytecode;
    }

    D3D12_SHADER_BYTECODE CreateShaderByteCode(Shader* shader, IDxcResult* pResults)
    {
        // Save shader binary.
        IDxcBlob* pShader = nullptr;
        IDxcBlobUtf16* pShaderName = nullptr;
        pResults->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(&pShader), &pShaderName);
        if (pShader == nullptr)
        {
            return D3D12_SHADER_BYTECODE{};
        }
        // fill out shader bytecode structure for pixel shader
        D3D12_SHADER_BYTECODE shaderBytecode = {};
        shaderBytecode.BytecodeLength = pShader->GetBufferSize();
        shaderBytecode.pShaderBytecode = pShader->GetBufferPointer();

        return shaderBytecode;
    }

    void CreateRootSignature(Shader* shader, IDxcResult* pResults)
    {
        IDxcBlob* pSig = nullptr;
        IDxcBlobUtf16* pSigName = nullptr;
        pResults->GetOutput(DXC_OUT_ROOT_SIGNATURE, IID_PPV_ARGS(&pSig), &pSigName);
        if (pSig != nullptr)
        {
            auto hr = gpu.device->CreateRootSignature(0, pSig->GetBufferPointer(), pSig->GetBufferSize(), IID_PPV_ARGS(&shader->rootSignature));
            if (!SUCCEEDED(hr))
            {
                seedAssert(false);
            }
        }
        else
        {
            IDxcBlob* pShader = nullptr;
            IDxcBlobUtf16* pShaderName = nullptr;
            pResults->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(&pShader), &pShaderName);
            auto hr = gpu.device->CreateRootSignature(1, pShader->GetBufferPointer(), pShader->GetBufferSize(), IID_PPV_ARGS(&shader->rootSignature));
            if (!SUCCEEDED(hr))
            {
                seedAssert(false);
            }
        }
    }

    void CreateCommandSignature(Shader* shader)
    {
        // Create the command signature used for indirect drawing.
        // Each command consists of a CBV update and a DrawInstanced call.
        D3D12_COMMAND_SIGNATURE_DESC commandSignatureDesc = {};

        if (shader->type == Shader::Type::Graphic)
            commandSignatureDesc.ByteStride = sizeof(HLSL::IndirectCommand);
        else if (shader->type == Shader::Type::Mesh)
            commandSignatureDesc.ByteStride = sizeof(HLSL::MeshDispatchArgs);
        else if (shader->type == Shader::Type::Compute)
            commandSignatureDesc.ByteStride = sizeof(HLSL::InstanceCullingDispatch);
        else if (shader->type == Shader::Type::Raytracing)
            commandSignatureDesc.ByteStride = sizeof(HLSL::RayDispatch);

        if (shader->type == Shader::Type::Graphic)
        {
            D3D12_INDIRECT_ARGUMENT_DESC argumentDescs[2] = {};
            argumentDescs[0].Type = D3D12_INDIRECT_ARGUMENT_TYPE_CONSTANT;
            argumentDescs[0].Constant.RootParameterIndex = InstanceIndexIndirectRegister;
            argumentDescs[0].Constant.Num32BitValuesToSet = 1;
            argumentDescs[0].Constant.DestOffsetIn32BitValues = 0;
            argumentDescs[1].Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW;

            commandSignatureDesc.pArgumentDescs = argumentDescs;
            commandSignatureDesc.NumArgumentDescs = _countof(argumentDescs);
            auto hr = gpu.device->CreateCommandSignature(&commandSignatureDesc, shader->rootSignature, IID_PPV_ARGS(&shader->commandSignature));
            if (FAILED(hr))
            {
                GPU::PrintDeviceRemovedReason(hr);
                seedAssert(false);
            }
        }
        else if (shader->type == Shader::Type::Mesh)
        {
            // One command per shader bucket (HLSL::MeshDispatchArgs): the GPU-only meshlet count goes
            // to b6, then one DispatchMesh covering the whole bucket. b5 (draw base offset) is
            // CPU-known and set per bucket in GBuffers::Render.
            D3D12_INDIRECT_ARGUMENT_DESC argumentDescs[2] = {};
            argumentDescs[0].Type = D3D12_INDIRECT_ARGUMENT_TYPE_CONSTANT;
            argumentDescs[0].Constant.RootParameterIndex = meshletIndexIndirectRegister;
            argumentDescs[0].Constant.Num32BitValuesToSet = 1;
            argumentDescs[0].Constant.DestOffsetIn32BitValues = 0;
            argumentDescs[1].Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH_MESH;

            commandSignatureDesc.pArgumentDescs = argumentDescs;
            commandSignatureDesc.NumArgumentDescs = _countof(argumentDescs);
            auto hr = gpu.device->CreateCommandSignature(&commandSignatureDesc, shader->rootSignature, IID_PPV_ARGS(&shader->commandSignature));
            if (FAILED(hr))
            {
                GPU::PrintDeviceRemovedReason(hr);
                seedAssert(false);
            }
        }
        else if (shader->type == Shader::Type::Compute)
        {
            D3D12_INDIRECT_ARGUMENT_DESC argumentDescs[3] = {};
            argumentDescs[0].Type = D3D12_INDIRECT_ARGUMENT_TYPE_CONSTANT;
            argumentDescs[0].Constant.RootParameterIndex = InstanceIndexIndirectRegister;
            argumentDescs[0].Constant.Num32BitValuesToSet = 1;
            argumentDescs[0].Constant.DestOffsetIn32BitValues = 0;
            argumentDescs[1].Type = D3D12_INDIRECT_ARGUMENT_TYPE_CONSTANT;
            argumentDescs[1].Constant.RootParameterIndex = meshletIndexIndirectRegister;
            argumentDescs[1].Constant.Num32BitValuesToSet = 1;
            argumentDescs[1].Constant.DestOffsetIn32BitValues = 0;
            argumentDescs[2].Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH;

            commandSignatureDesc.pArgumentDescs = argumentDescs;
            commandSignatureDesc.NumArgumentDescs = _countof(argumentDescs);
            auto hr = gpu.device->CreateCommandSignature(&commandSignatureDesc, shader->rootSignature, IID_PPV_ARGS(&shader->commandSignature));
            if (FAILED(hr))
            {
                GPU::PrintDeviceRemovedReason(hr);
                seedAssert(false);
            }
        }
        else if (shader->type == Shader::Type::Raytracing)
        {
            D3D12_INDIRECT_ARGUMENT_DESC argumentDescs[3] = {};
            argumentDescs[0].Type = D3D12_INDIRECT_ARGUMENT_TYPE_CONSTANT;
            argumentDescs[0].Constant.RootParameterIndex = InstanceIndexIndirectRegister;
            argumentDescs[0].Constant.Num32BitValuesToSet = 1;
            argumentDescs[0].Constant.DestOffsetIn32BitValues = 0;
            argumentDescs[1].Type = D3D12_INDIRECT_ARGUMENT_TYPE_CONSTANT;
            argumentDescs[1].Constant.RootParameterIndex = meshletIndexIndirectRegister;
            argumentDescs[1].Constant.Num32BitValuesToSet = 1;
            argumentDescs[1].Constant.DestOffsetIn32BitValues = 0;
            argumentDescs[2].Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH_RAYS;

            commandSignatureDesc.pArgumentDescs = argumentDescs;
            commandSignatureDesc.NumArgumentDescs = _countof(argumentDescs);
            auto hr = gpu.device->CreateCommandSignature(&commandSignatureDesc, shader->rootSignature, IID_PPV_ARGS(&shader->commandSignature));
            if (FAILED(hr))
            {
                GPU::PrintDeviceRemovedReason(hr);
                seedAssert(false);
            }
        }


    }

    class RTPSOHelper
    {
    public:
        RTPSOHelper(Shader* _shader)
        {
            shader = _shader;
            payloadConfigMax = { 0, 0 };
        }

        void Reserve(uint numHitGroups, uint numMissShaders)
        {
            hitGroups.reserve(numHitGroups);
        }

        void AddPayloadConfig(uint maxPayloadSize, uint maxAttributeSize)
        {
            D3D12_RAYTRACING_SHADER_CONFIG payloadConfig = {};
            payloadConfig.MaxPayloadSizeInBytes = maxPayloadSize;
            payloadConfig.MaxAttributeSizeInBytes = maxAttributeSize;
            payloadConfigs.push_back(payloadConfig);
            payloadAssociation.resize(payloadConfigs.size());
            exportsPerPayloadConfig.resize(payloadConfigs.size());
        }

        void AddRaygen(std::wstring name)
        {
            shader->rayGen.push_back(name);

            allExportsStr.push_back(GetCachedStr(name));
            raygenExportsStr.push_back(GetCachedStr(name));
            raygenAndMissExportsStr.push_back(GetCachedStr(name));
        }

        void AddMiss(std::wstring name, uint payloadIndex)
        {
            shader->miss.push_back(name);

            allExportsStr.push_back(GetCachedStr(name));
            raygenAndMissExportsStr.push_back(GetCachedStr(name));
            exportsPerPayloadConfig[payloadIndex].push_back(GetCachedStr(name));
        }

        void AddHitGroup(std::wstring name, std::wstring closestHit, std::wstring anyHit, uint payloadIndex)
        {
            shader->hitGroups.push_back(name);

            //allExportsStr.push_back(GetCachedStr(name));
            allExportsStr.push_back(GetCachedStr(closestHit));
            allExportsStr.push_back(GetCachedStr(anyHit));
            
            exportsPerPayloadConfig[payloadIndex].push_back(GetCachedStr(closestHit));
            exportsPerPayloadConfig[payloadIndex].push_back(GetCachedStr(anyHit));
            hitGroups.push_back({ GetCachedStr(name), D3D12_HIT_GROUP_TYPE_TRIANGLES, GetCachedStr(anyHit), GetCachedStr(closestHit), nullptr /*intersection name*/ });
        }

        uint Build()
        {
            for (uint i = 0; i < allExportsStr.size(); i++)
            {
                allExportsDesc.push_back({ allExportsStr[i], nullptr, D3D12_EXPORT_FLAG_NONE});
            }

            for (uint i = 0; i < payloadConfigs.size(); i++)
            {
                payloadConfigMax.MaxPayloadSizeInBytes = max(payloadConfigMax.MaxPayloadSizeInBytes, payloadConfigs[i].MaxPayloadSizeInBytes);
                payloadConfigMax.MaxAttributeSizeInBytes = max(payloadConfigMax.MaxAttributeSizeInBytes, payloadConfigs[i].MaxAttributeSizeInBytes);
            }

            return
                1 +                                     // payloadconfig (only the max from all the configs)
                3 +                                     // Raygen and miss shaders : declaration + shader payload association
                (uint)hitGroups.size() * 2 +                  // Hit group : declarations + shader payload association
                1 +                                     // Empty global root signatures <- real root sig !!
                1 +                                     // Empty local root signatures <- can be use for some local param for each hit group. juste one empty local dummy for now
                1;                                      // Final pipeline subobject
        }

        Shader* shader;

        LPCWSTR GetCachedStr(std::wstring str)
        {
            for (uint i = 0; i < strCacheIndex; i++)
            {
                if (strCache[i] == str)
                    return strCache[i].c_str();
            }
            if (strCacheIndex < 128)
            {
                strCache[strCacheIndex] = str;
                return strCache[strCacheIndex++].c_str();
            }
            else
            {
                seedAssert(false); // too many unique strings, increase cache size or use a better system
                return L"";
            }
        }
        std::wstring strCache[128];
        uint strCacheIndex = 0;

        std::vector<D3D12_RAYTRACING_SHADER_CONFIG> payloadConfigs;
        D3D12_RAYTRACING_SHADER_CONFIG payloadConfigMax;
        std::vector<D3D12_SUBOBJECT_TO_EXPORTS_ASSOCIATION> payloadAssociation;
        std::vector<LPCWSTR> allExportsStr;
        std::vector<D3D12_EXPORT_DESC> allExportsDesc;
        std::vector<LPCWSTR> raygenExportsStr;
        std::vector<LPCWSTR> raygenAndMissExportsStr;
        std::vector<std::vector<LPCWSTR>> exportsPerPayloadConfig;
        std::vector<D3D12_HIT_GROUP_DESC> hitGroups;
    };

    // https://www.realtimerendering.com/raytracinggems/unofficial_RayTracingGems_v1.5.pdf
    // https://www.willusher.io/graphics/2019/11/20/the-sbt-three-ways/
    // https://computergraphics.stackexchange.com/questions/10151/hit-group-export-already-defined
    void CreateRTShaderLibrary(Shader* shader, IDxcResult* pResults)
    {
        if (shader->type != Shader::Type::Raytracing)
            return;

        RTPSOHelper rtShader(shader);
        rtShader.Reserve(2, 2);  // Pre-reserve space for 2 hit groups and 2 miss shaders
        rtShader.AddPayloadConfig(sizeof(uint) * 6, sizeof(uint) * 2); // full payload for primary rays
        rtShader.AddPayloadConfig(sizeof(uint) * 3, sizeof(uint) * 2); // smaller payload for shadow rays
        rtShader.AddRaygen(L"RayGen");
        rtShader.AddHitGroup(L"HitGroup", L"ClosestHit", L"AnyHit", 0);
        rtShader.AddHitGroup(L"HitGroupShadow", L"ClosestHitShadow", L"AnyHitShadow", 1);
        rtShader.AddMiss(L"Miss", 0);
        rtShader.AddMiss(L"MissShadow", 1);
        UINT64 subobjectCount = rtShader.Build();

        // The pipeline is made of a set of sub-objects, representing the DXIL libraries, hit group
        // declarations, root signature associations, plus some configuration objects
        // Initialize a vector with the target object count. It is necessary to make the allocation before
        // adding subobjects as some subobjects reference other subobjects by pointer. Using push_back may
        // reallocate the array and invalidate those pointers.
        std::vector<D3D12_STATE_SUBOBJECT> subobjects(subobjectCount);
        UINT currentIndex = 0;

        // Add a subobject for the shader payload configuration
        D3D12_STATE_SUBOBJECT shaderConfigObject = {};
        shaderConfigObject.Type = D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_SHADER_CONFIG;
        shaderConfigObject.pDesc = &rtShader.payloadConfigMax;
        subobjects[currentIndex++] = shaderConfigObject;

        IDxcBlob* rtLibrary;
        pResults->GetResult(&rtLibrary);
        D3D12_DXIL_LIBRARY_DESC libDesc;
        libDesc.DXILLibrary.BytecodeLength = rtLibrary->GetBufferSize();
        libDesc.DXILLibrary.pShaderBytecode = rtLibrary->GetBufferPointer();
        libDesc.NumExports = (uint)rtShader.allExportsDesc.size();
        libDesc.pExports = rtShader.allExportsDesc.data();
        // Add all the DXIL libraries
        D3D12_STATE_SUBOBJECT libSubobject = {};
        libSubobject.Type = D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY;
        libSubobject.pDesc = &libDesc;
        subobjects[currentIndex++] = libSubobject;

        D3D12_SUBOBJECT_TO_EXPORTS_ASSOCIATION shaderPayloadAssociation = {};
        shaderPayloadAssociation.NumExports = (uint)rtShader.raygenExportsStr.size();
        shaderPayloadAssociation.pExports = rtShader.raygenExportsStr.data();
        shaderPayloadAssociation.pSubobjectToAssociate = &subobjects[0];

        // Create and store the payload association object
        D3D12_STATE_SUBOBJECT shaderPayloadAssociationObject = {};
        shaderPayloadAssociationObject.Type = D3D12_STATE_SUBOBJECT_TYPE_SUBOBJECT_TO_EXPORTS_ASSOCIATION;
        shaderPayloadAssociationObject.pDesc = &shaderPayloadAssociation;
        subobjects[currentIndex++] = shaderPayloadAssociationObject;

        // Add all the hit group declarations
        for (uint i = 0; i < rtShader.hitGroups.size(); i++)
        {
            D3D12_STATE_SUBOBJECT hitGroup = {};
            hitGroup.Type = D3D12_STATE_SUBOBJECT_TYPE_HIT_GROUP;
            hitGroup.pDesc = &rtShader.hitGroups[i];
            subobjects[currentIndex++] = hitGroup;
        }

        for (uint i = 0; i < rtShader.exportsPerPayloadConfig.size(); i++)
        {
            D3D12_SUBOBJECT_TO_EXPORTS_ASSOCIATION& shaderPayloadAssociation = rtShader.payloadAssociation[i];
            shaderPayloadAssociation.NumExports = (uint)rtShader.exportsPerPayloadConfig[i].size();
            shaderPayloadAssociation.pExports = rtShader.exportsPerPayloadConfig[i].data();
            shaderPayloadAssociation.pSubobjectToAssociate = &subobjects[0];

            // Create and store the payload association object
            D3D12_STATE_SUBOBJECT shaderPayloadAssociationObject = {};
            shaderPayloadAssociationObject.Type = D3D12_STATE_SUBOBJECT_TYPE_SUBOBJECT_TO_EXPORTS_ASSOCIATION;
            shaderPayloadAssociationObject.pDesc = &shaderPayloadAssociation;
            subobjects[currentIndex++] = shaderPayloadAssociationObject;
        }

        // The pipeline construction always requires an empty global root signature <- NOT A DUMMY ! I have a real global rootsig
        D3D12_STATE_SUBOBJECT globalRootSig;
        globalRootSig.Type = D3D12_STATE_SUBOBJECT_TYPE_GLOBAL_ROOT_SIGNATURE;
        ID3D12RootSignature* dgSig = shader->rootSignature;
        globalRootSig.pDesc = &dgSig;
        subobjects[currentIndex++] = globalRootSig;

#if 0 // no local sigroot
        // The root signature association requires two objects for each: one to declare the root
        // signature, and another to associate that root signature to a set of symbols
        for (RootSignatureAssociation& assoc : m_rootSignatureAssociations)
        {
            // Add a subobject to declare the root signature
            D3D12_STATE_SUBOBJECT rootSigObject = {};
            rootSigObject.Type = D3D12_STATE_SUBOBJECT_TYPE_LOCAL_ROOT_SIGNATURE;
            rootSigObject.pDesc = &assoc.m_rootSignature;

            subobjects[currentIndex++] = rootSigObject;

            // Add a subobject for the association between the exported shader symbols and the root
            // signature
            assoc.m_association.NumExports = static_cast<UINT>(assoc.m_symbolPointers.size());
            assoc.m_association.pExports = assoc.m_symbolPointers.data();
            assoc.m_association.pSubobjectToAssociate = &subobjects[(currentIndex - 1)];

            D3D12_STATE_SUBOBJECT rootSigAssociationObject = {};
            rootSigAssociationObject.Type = D3D12_STATE_SUBOBJECT_TYPE_SUBOBJECT_TO_EXPORTS_ASSOCIATION;
            rootSigAssociationObject.pDesc = &assoc.m_association;

            subobjects[currentIndex++] = rootSigAssociationObject;
        }

#endif
        // The pipeline construction always requires an empty local root signature
        D3D12_STATE_SUBOBJECT dummyLocalRootSig;
        dummyLocalRootSig.Type = D3D12_STATE_SUBOBJECT_TYPE_LOCAL_ROOT_SIGNATURE;
        ID3D12RootSignature* dlSig = CreateDummyRootSignatures();
        dummyLocalRootSig.pDesc = &dlSig;
        subobjects[currentIndex++] = dummyLocalRootSig;

        // Add a subobject for the ray tracing pipeline configuration
        // CONFIG1 so the pipeline can opt into opacity micromaps (required to trace a TLAS
        // referencing OMM-linked BLAS); plain CONFIG on pre-1.2 tiers
        D3D12_RAYTRACING_PIPELINE_CONFIG1 pipelineConfig = {};
        pipelineConfig.MaxTraceRecursionDepth = HLSL::maxRTDepth;
        pipelineConfig.Flags = gpu.features.raytracingTier12 ? D3D12_RAYTRACING_PIPELINE_FLAG_ALLOW_OPACITY_MICROMAPS : D3D12_RAYTRACING_PIPELINE_FLAG_NONE;

        D3D12_STATE_SUBOBJECT pipelineConfigObject = {};
        pipelineConfigObject.Type = gpu.features.raytracingTier12 ? D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_PIPELINE_CONFIG1 : D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_PIPELINE_CONFIG;
        pipelineConfigObject.pDesc = &pipelineConfig;
        subobjects[currentIndex++] = pipelineConfigObject;

        // Describe the ray tracing pipeline state object
        D3D12_STATE_OBJECT_DESC pipelineDesc = {};
        pipelineDesc.Type = D3D12_STATE_OBJECT_TYPE_RAYTRACING_PIPELINE;
        pipelineDesc.NumSubobjects = currentIndex; // static_cast<UINT>(subobjects.size());
        pipelineDesc.pSubobjects = subobjects.data();

        // Create the state object
        HRESULT hr = gpu.device->CreateStateObject(&pipelineDesc, IID_PPV_ARGS(&shader->rtStateObject));
        if (FAILED(hr))
        {
            //throw std::logic_error("Could not create the raytracing state object");
            std::cout << " !! Could not create the raytracing state object !! \n";
            assert(true);
        }

        hr = shader->rtStateObject->QueryInterface(&shader->rtStateObjectProps);
        if (FAILED(hr))
        {
            //throw std::logic_error("Could not create the raytracing state object");
            std::cout << " !! Could not create the raytracing state object !! \n";
            assert(true);
        }
    }
    ID3D12RootSignature* CreateDummyRootSignatures()
    {
        // Creation of the global root signature
        D3D12_ROOT_SIGNATURE_DESC rootDesc = {};
        rootDesc.NumParameters = 0;
        rootDesc.pParameters = nullptr;
        // A global root signature is the default, hence this flag
        rootDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

        HRESULT hr = 0;

        ID3DBlob* serializedRootSignature;
        ID3DBlob* error;
        ID3D12RootSignature* m_dummyLocalRootSignature;

        // Create the local root signature, reusing the same descriptor but altering the creation flag
        rootDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_LOCAL_ROOT_SIGNATURE;
        hr = D3D12SerializeRootSignature(&rootDesc, D3D_ROOT_SIGNATURE_VERSION_1, &serializedRootSignature, &error);
        if (FAILED(hr))
        {
            //throw std::logic_error("Could not serialize the local root signature");
        }
        hr = gpu.device->CreateRootSignature(0, serializedRootSignature->GetBufferPointer(), serializedRootSignature->GetBufferSize(), IID_PPV_ARGS(&m_dummyLocalRootSignature));

        serializedRootSignature->Release();
        if (FAILED(hr))
        {
            //throw std::logic_error("Could not create the local root signature");
        }
        return m_dummyLocalRootSignature;
    }

    ID3D12PipelineState* CreatePSO(PipelineStateStream& stream)
    {
        ID3D12PipelineState* pso = nullptr;
        D3D12_SHADER_BYTECODE& vs = stream.VS;
        D3D12_SHADER_BYTECODE& ms = stream.MS;
        D3D12_SHADER_BYTECODE& cs = stream.CS;
        if (vs.pShaderBytecode != nullptr || ms.pShaderBytecode != nullptr || cs.pShaderBytecode != nullptr)
        {
            D3D12_PIPELINE_STATE_STREAM_DESC pipelineStateStreamDesc = { sizeof(PipelineStateStream), &stream };
            HRESULT hr = gpu.device->CreatePipelineState(&pipelineStateStreamDesc, IID_PPV_ARGS(&pso));
            if (FAILED(hr))
            {
                GPU::PrintDeviceRemovedReason(hr);
                pso = nullptr;
            }
        }

        return pso;
    }

    // Raytracing libraries (lib_6_x) only reflect as ID3D12LibraryReflection: asking for an
    // ID3D12ShaderReflection fails with E_NOINTERFACE. Stats are summed over the library's functions
    // (temp registers: the worst one); no thread group or outputs to read.
    void LibraryReflection(IDxcResult* pResults, ReflectionStats* outStats)
    {
        IDxcBlob* pReflectionData = nullptr;
        pResults->GetOutput(DXC_OUT_REFLECTION, IID_PPV_ARGS(&pReflectionData), nullptr);
        if (pReflectionData == nullptr)
            return;
        DxcBuffer reflectionBuffer;
        reflectionBuffer.Ptr = pReflectionData->GetBufferPointer();
        reflectionBuffer.Size = pReflectionData->GetBufferSize();
        reflectionBuffer.Encoding = 0;
        ID3D12LibraryReflection* pLibraryReflection = nullptr;
        HRESULT hr = DxcUtils->CreateReflection(&reflectionBuffer, IID_PPV_ARGS(&pLibraryReflection));
        pReflectionData->Release();
        if (FAILED(hr))
        {
            IOs::Log("library reflection failed (hr 0x{:08X})", (uint)hr);
            return;
        }

        D3D12_LIBRARY_DESC libDesc;
        pLibraryReflection->GetDesc(&libDesc);
        ReflectionStats stats{};
        for (uint i = 0; i < libDesc.FunctionCount; i++)
        {
            D3D12_FUNCTION_DESC fnDesc;
            pLibraryReflection->GetFunctionByIndex(i)->GetDesc(&fnDesc);
            stats.instrTotal += fnDesc.InstructionCount;
            stats.instrFloat += fnDesc.FloatInstructionCount;
            stats.instrInt += fnDesc.IntInstructionCount;
            stats.instrTex += fnDesc.TextureLoadInstructions;
            stats.tempRegs = std::max(stats.tempRegs, (uint)fnDesc.TempRegisterCount);
        }
        pLibraryReflection->Release();
        if (outStats != nullptr)
            *outStats = stats;
    }

    void ShaderReflection(IDxcResult* pResults, Shader* shader = NULL, ReflectionStats* outStats = nullptr)
    {
        // Reflection to get custom cbuffer layout
        IDxcBlob* pReflectionData;
        pResults->GetOutput(DXC_OUT_REFLECTION, IID_PPV_ARGS(&pReflectionData), nullptr);
        DxcBuffer reflectionBuffer;
        reflectionBuffer.Ptr = pReflectionData->GetBufferPointer();
        reflectionBuffer.Size = pReflectionData->GetBufferSize();
        reflectionBuffer.Encoding = 0;
        ID3D12ShaderReflection* pShaderReflection;
        HRESULT hr = DxcUtils->CreateReflection(&reflectionBuffer, IID_PPV_ARGS(&pShaderReflection));
        if (FAILED(hr))
        {
            GPU::PrintDeviceRemovedReason(hr);
            return;
        }

        D3D12_SHADER_DESC refDesc;
        pShaderReflection->GetDesc(&refDesc);

        std::cout << "InstructionCounts (float | int | texture | total): " << refDesc.FloatInstructionCount << " | " << refDesc.IntInstructionCount << " | " << refDesc.TextureLoadInstructions << " | " << refDesc.InstructionCount << " -- TempRegisterCount : " << refDesc.TempRegisterCount << std::endl;

        {
            uint x = 0, y = 0, z = 0;
            pShaderReflection->GetThreadGroupSize(&x, &y, &z);
            if (outStats != nullptr)
            {
                outStats->instrTotal = refDesc.InstructionCount;
                outStats->instrFloat = refDesc.FloatInstructionCount;
                outStats->instrInt = refDesc.IntInstructionCount;
                outStats->instrTex = refDesc.TextureLoadInstructions;
                outStats->tempRegs = refDesc.TempRegisterCount;
                outStats->threadGroup = uint3(x, y, z);
            }
        }

        if (shader != NULL)
        {
            uint x;
            uint y;
            uint z;
            pShaderReflection->GetThreadGroupSize(&x, &y, &z);
            shader->numthreads = uint3(x, y, z);

            // Read input layout description from shader info
            for (uint i = 0; i < refDesc.OutputParameters; i++)
            {
                D3D12_SIGNATURE_PARAMETER_DESC paramDesc;
                pShaderReflection->GetOutputParameterDesc(i, &paramDesc);

                // Create the SO Declaration
                D3D12_SO_DECLARATION_ENTRY entry;
                entry.SemanticIndex = paramDesc.SemanticIndex;
                entry.SemanticName = paramDesc.SemanticName;
                entry.Stream = paramDesc.Stream;
                entry.StartComponent = 0; // Assume starting at 0
                entry.OutputSlot = 0; // Assume the first output slot

                DXGI_FORMAT format;
                // determine DXGI format
                if (paramDesc.Mask == 1)
                {
                    if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_UINT32) format = DXGI_FORMAT_R32_UINT;
                    else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_SINT32) format = DXGI_FORMAT_R32_SINT;
                    else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_FLOAT32) format = DXGI_FORMAT_R32_FLOAT;
                }
                else if (paramDesc.Mask <= 3)
                {
                    if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_UINT32) format = DXGI_FORMAT_R32G32_UINT;
                    else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_SINT32) format = DXGI_FORMAT_R32G32_SINT;
                    else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_FLOAT32) format = DXGI_FORMAT_R32G32_FLOAT;
                }
                else if (paramDesc.Mask <= 7)
                {
                    if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_UINT32) format = DXGI_FORMAT_R32G32B32_UINT;
                    else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_SINT32) format = DXGI_FORMAT_R32G32B32_SINT;
                    else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_FLOAT32) format = DXGI_FORMAT_R32G32B32_FLOAT;
                }
                else if (paramDesc.Mask <= 15)
                {
                    if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_UINT32) format = DXGI_FORMAT_R32G32B32A32_UINT;
                    else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_SINT32) format = DXGI_FORMAT_R32G32B32A32_SINT;
                    else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_FLOAT32) format = DXGI_FORMAT_R32G32B32A32_FLOAT;
                }

                shader->outputs.push_back(format);
            }
        }
        /*
        if (shader != NULL)
        {
            for (uint j = 0; j < refDesc.ConstantBuffers; j++)
            {
                ID3D12ShaderReflectionConstantBuffer* resource = pShaderReflection->GetConstantBufferByIndex(j);
                D3D12_SHADER_BUFFER_DESC bufDesc;
                resource->GetDesc(&bufDesc);
                if (strcmp(bufDesc.Name, "materials[0]") == 0)
                {
                    for (uint k = 0; k < bufDesc.Variables; k++)
                    {
                        ID3D12ShaderReflectionVariable* matVar = resource->GetVariableByIndex(k);
                        D3D12_SHADER_VARIABLE_DESC matDesc = {};
                        matVar->GetDesc(&matDesc);
                        D3D12_SHADER_TYPE_DESC matTypeDesc;
                        ID3D12ShaderReflectionType* matType = matVar->GetType();
                        matType->GetDesc(&matTypeDesc);



                        //std::cout << "\n struct Material \n {";
                        for (uint l = 0; l < matTypeDesc.Members; l++)
                        {
                            LPCSTR memberName = matType->GetMemberTypeName(l);
                            ID3D12ShaderReflectionType* memberType = matType->GetMemberTypeByIndex(l);
                            D3D12_SHADER_TYPE_DESC memberTypeDesc;
                            memberType->GetDesc(&memberTypeDesc);

                            shader->propertiesMemoryPointers[memberName] = memberTypeDesc;

                            //std::cout << "\n     " << memberName << " " << memberTypeDesc.Type;
                        }
                        //std::cout << "\n }";

                    }
                }
            }

            // Create imput Layout
            if (inputLayoutElements != NULL)
            {
                // Read input layout description from shader info
                for (uint i = 0; i < refDesc.InputParameters; i++)
                {
                    D3D12_SIGNATURE_PARAMETER_DESC paramDesc;
                    pShaderReflection->GetInputParameterDesc(i, &paramDesc);

                    if (strncmp("SV_", paramDesc.SemanticName, 3) == 0)
                    {
                        continue;
                    }

                    // fill out input element desc
                    D3D12_INPUT_ELEMENT_DESC elementDesc;
                    elementDesc.SemanticName = paramDesc.SemanticName;
                    elementDesc.SemanticIndex = paramDesc.SemanticIndex;
                    elementDesc.InputSlot = i < VERTICE_BUFFERS_COUNT ? i : VERTICE_BUFFERS_COUNT - 1;
                    elementDesc.AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT;
                    elementDesc.InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA;
                    elementDesc.InstanceDataStepRate = 0;

                    // determine DXGI format
                    if (paramDesc.Mask == 1)
                    {
                        if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_UINT32) elementDesc.Format = DXGI_FORMAT_R32_UINT;
                        else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_SINT32) elementDesc.Format = DXGI_FORMAT_R32_SINT;
                        else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_FLOAT32) elementDesc.Format = DXGI_FORMAT_R32_FLOAT;
                    }
                    else if (paramDesc.Mask <= 3)
                    {
                        if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_UINT32) elementDesc.Format = DXGI_FORMAT_R32G32_UINT;
                        else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_SINT32) elementDesc.Format = DXGI_FORMAT_R32G32_SINT;
                        else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_FLOAT32) elementDesc.Format = DXGI_FORMAT_R32G32_FLOAT;
                    }
                    else if (paramDesc.Mask <= 7)
                    {
                        if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_UINT32) elementDesc.Format = DXGI_FORMAT_R32G32B32_UINT;
                        else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_SINT32) elementDesc.Format = DXGI_FORMAT_R32G32B32_SINT;
                        else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_FLOAT32) elementDesc.Format = DXGI_FORMAT_R32G32B32_FLOAT;
                    }
                    else if (paramDesc.Mask <= 15)
                    {
                        if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_UINT32) elementDesc.Format = DXGI_FORMAT_R32G32B32A32_UINT;
                        else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_SINT32) elementDesc.Format = DXGI_FORMAT_R32G32B32A32_SINT;
                        else if (paramDesc.ComponentType == D3D_REGISTER_COMPONENT_FLOAT32) elementDesc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
                    }

                    //save element desc
                    inputLayoutElements->push_back(elementDesc);
                }
            }

            // Create imput Layout

        }
        */
    }

    static constexpr const char* shadersPath = "src\\Shaders\\";
    // Where shadersPath really is on disk. shadersPath stays in every shader asset path and id
    // ("src\Shaders\mesh.hlsl|DefaultG", hashed and saved in .seed files), so only the file accesses
    // go through Resolve(). Dev: the same, relative to the cwd (SeeD\). Deploy: <exe>\shaders\ (Main.cpp).
    static inline String shaderRoot = shadersPath;
    static String Resolve(const String& path)
    {
        std::string p = (std::string)path;
        size_t prefix = strlen(shadersPath);
        if (p.compare(0, prefix, shadersPath) == 0)
            return shaderRoot + p.substr(prefix);
        return path;
    }

    // One "#pragma <stage> <PublicName> <entry...> [defines]" line: how a .hlsl declares the
    // shader variations it holds. <PublicName> is what goes after '|' in a shader asset path
    // ("src\Shaders\mesh.hlsl|DefaultG"). Parse() below compiles from these, and the editor's
    // shader picker (Components::ShaderPropertyDraw, Editor.h) lists from them -- one reader for both,
    // so the picker can never offer a variation the compiler wouldn't find.
    struct Variation
    {
        String stage;               // gBuffer / zPrepass / forward / debug / compute / raytracing
        String name;                // the PublicName
        String file;                // the .hlsl it was declared in (may be an #include of the picked one)
        std::vector<String> tokens; // the whole line, padded so the optional tokens need no bounds check
    };

    // One row per #pragma stage: `#pragma <stage> <Name> <entry1> [<entry2>] [<defines>]`.
    // entry1 is tokens[3] (compiled with firstProfile), entry2 tokens[4] (pixel shader, when the stage
    // has one); the defines follow the last entry. The last compiled stage is reflected (numthreads,
    // pixel outputs).
    struct Stage
    {
        const char* name;
        Shader::Type type;
        const char* firstProfile;   // ms / vs / cs / lib
        const char* pixelProfile;   // nullptr: no pixel shader
        bool lineList;              // debug lines: no depth, line topology
        bool cullBackVariant;       // also build psoCullBack (single-sided gBuffer buckets)
    };
    static constexpr Stage stages[] =
    {
        { "gBuffer",    Shader::Type::Mesh,       "ms_6_9",  "ps_6_9", false, true  },
        { "zPrepass",   Shader::Type::Mesh,       "ms_6_9",  nullptr,  false, false },
        { "forward",    Shader::Type::Mesh,       "ms_6_9",  "ps_6_9", false, false },
        { "debug",      Shader::Type::Graphic,    "vs_6_9",  "ps_6_9", true,  false },
        { "compute",    Shader::Type::Compute,    "cs_6_9",  nullptr,  false, false },
        { "raytracing", Shader::Type::Raytracing, "lib_6_9", nullptr,  false, false },
    };
    static const Stage* FindStage(const String& stage)
    {
        for (const Stage& s : stages)
            if (stage == s.name)
                return &s;
        return nullptr;
    }
    static bool IsKnownStage(const String& stage)
    {
        return FindStage(stage) != nullptr;
    }

    // Render target formats declared in the shader source, by SV_Target index:
    //     float2 motion : SV_Target1; // DXGI_FORMAT_R32G32_FLOAT
    // They win over the reflected ones, which can only say 32-bit per channel (a float4 output
    // reflects as R32G32B32A32_FLOAT whatever texture it is written to). Must be declared before
    // the #pragma that compiles the shader (Parse reads the file and its includes in order).
    using DeclaredTargets = std::map<uint, DXGI_FORMAT>;
    static DXGI_FORMAT FormatFromName(const String& name)
    {
        static const std::pair<const char*, DXGI_FORMAT> formats[] =
        {
            { "DXGI_FORMAT_R32G32B32A32_FLOAT",  DXGI_FORMAT_R32G32B32A32_FLOAT },
            { "DXGI_FORMAT_R32G32B32A32_UINT",   DXGI_FORMAT_R32G32B32A32_UINT },
            { "DXGI_FORMAT_R16G16B16A16_FLOAT",  DXGI_FORMAT_R16G16B16A16_FLOAT },
            { "DXGI_FORMAT_R16G16B16A16_UNORM",  DXGI_FORMAT_R16G16B16A16_UNORM },
            { "DXGI_FORMAT_R11G11B10_FLOAT",     DXGI_FORMAT_R11G11B10_FLOAT },
            { "DXGI_FORMAT_R10G10B10A2_UNORM",   DXGI_FORMAT_R10G10B10A2_UNORM },
            { "DXGI_FORMAT_R8G8B8A8_UNORM",      DXGI_FORMAT_R8G8B8A8_UNORM },
            { "DXGI_FORMAT_R8G8B8A8_UNORM_SRGB", DXGI_FORMAT_R8G8B8A8_UNORM_SRGB },
            { "DXGI_FORMAT_R32G32_FLOAT",        DXGI_FORMAT_R32G32_FLOAT },
            { "DXGI_FORMAT_R32G32_UINT",         DXGI_FORMAT_R32G32_UINT },
            { "DXGI_FORMAT_R16G16_FLOAT",        DXGI_FORMAT_R16G16_FLOAT },
            { "DXGI_FORMAT_R16G16_UNORM",        DXGI_FORMAT_R16G16_UNORM },
            { "DXGI_FORMAT_R8G8_UNORM",          DXGI_FORMAT_R8G8_UNORM },
            { "DXGI_FORMAT_R32_FLOAT",           DXGI_FORMAT_R32_FLOAT },
            { "DXGI_FORMAT_R32_UINT",            DXGI_FORMAT_R32_UINT },
            { "DXGI_FORMAT_R16_FLOAT",           DXGI_FORMAT_R16_FLOAT },
            { "DXGI_FORMAT_R16_UINT",            DXGI_FORMAT_R16_UINT },
            { "DXGI_FORMAT_R8_UNORM",            DXGI_FORMAT_R8_UNORM },
        };
        for (auto& f : formats)
            if (name == f.first)
                return f.second;
        return DXGI_FORMAT_UNKNOWN;
    }
    // Reads `SV_Target<N> ... // DXGI_FORMAT_xxx` from one source line.
    static void ParseDeclaredTarget(const String& line, DeclaredTargets& targets)
    {
        size_t semantic = line.find("SV_Target");
        size_t comment = line.find("//");
        if (semantic == std::string::npos || comment == std::string::npos || comment < semantic)
            return;
        size_t formatStart = line.find("DXGI_FORMAT_", comment);
        if (formatStart == std::string::npos)
            return;
        size_t formatEnd = formatStart;
        while (formatEnd < line.size() && (isalnum((unsigned char)line[formatEnd]) || line[formatEnd] == '_'))
            formatEnd++;
        String formatName = line.substr(formatStart, formatEnd - formatStart);
        DXGI_FORMAT format = FormatFromName(formatName);
        if (format == DXGI_FORMAT_UNKNOWN)
        {
            IOs::Log("unknown render target format {} in: {}", formatName.c_str(), line.c_str());
            return;
        }
        uint index = (uint)atoi(line.c_str() + semantic + strlen("SV_Target"));
        targets[index] = format;
    }

    bool BuildVariation(Shader& shader, String& file, const Stage& stage, Variation& variation, const DeclaredTargets& declaredTargets)
    {
        auto& tokens = variation.tokens;
        bool hasPixel = stage.pixelProfile != nullptr;
        bool isLib = stage.type == Shader::Type::Raytracing;
        uint definesToken = isLib ? 3 : (hasPixel ? 5 : 4);
        auto defines = tokens[definesToken].Split(",");

        shader.type = stage.type;
        D3D12_SHADER_BYTECODE first = Compile(file, isLib ? String("") : tokens[3], stage.firstProfile, hasPixel ? nullptr : &shader, &defines);
        if (isLib)
            return first.BytecodeLength != 0; // state object built by the RT pass, no PSO here

        PipelineStateStream stream{};
        switch (stage.type)
        {
        case Shader::Type::Mesh: stream.MS = first; break;
        case Shader::Type::Graphic: stream.VS = first; break;
        case Shader::Type::Compute: stream.CS = first; stream.pRootSignature = shader.rootSignature; break;
        default: break;
        }

        if (hasPixel)
        {
            stream.PS = Compile(file, tokens[4], stage.pixelProfile, &shader, &defines);
            for (auto& [index, format] : declaredTargets)
                if (index < shader.outputs.size())
                    shader.outputs[index] = format;

            D3D12_RT_FORMAT_ARRAY RTVFormats = {};
            RTVFormats.NumRenderTargets = (uint)shader.outputs.size();
            for (uint i = 0; i < (uint)shader.outputs.size(); i++)
                RTVFormats.RTFormats[i] = shader.outputs[i];
            stream.RTFormats = RTVFormats;
        }

        if (stage.lineList)
        {
            stream.DSVFormat = DXGI_FORMAT_UNKNOWN;
            stream.PrimitiveTopology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE;
            shader.primitiveTopology = D3D_PRIMITIVE_TOPOLOGY_LINELIST;
        }

        shader.pso = CreatePSO(stream);
        bool compiled = shader.pso != nullptr;

        if (stage.cullBackVariant)
        {
            // single-sided material buckets draw with back-face culling (GBuffers::Render);
            // pso keeps the CULL_NONE default for double-sided ones
            D3D12_RASTERIZER_DESC& raster = stream.Rasterizer;
            raster.CullMode = D3D12_CULL_MODE_BACK;
            // the import (aiProcess_MakeLeftHanded | aiProcess_FlipWindingOrder) produces the D3D
            // convention: left-handed, CLOCKWISE front faces -- the stream default (TRUE) only never
            // mattered because everything else draws with CULL_NONE
            raster.FrontCounterClockwise = FALSE;
            shader.psoCullBack = CreatePSO(stream);
            compiled &= shader.psoCullBack != nullptr;
        }
        return compiled;
    }

    // False for any line that isn't a variation declaration (#pragma once, an unknown stage, ...).
    static bool ParsePragma(String line, Variation& out)
    {
        if (!line._Starts_with("#pragma "))
            return false;

        out.tokens = line.Split(" ");
        // add empty strings for the optional entry/define tokens to avoid checking if a token is there
        for (uint i = (uint)out.tokens.size(); i < 10; i++)
            out.tokens.push_back("");

        out.stage = out.tokens[1];
        out.name = out.tokens[2];
        return out.name.size() > 0 && IsKnownStage(out.stage);
    }

    // Every variation `file` declares, following #include exactly like Parse() does: a variation
    // declared in an included file IS compilable through the includer, so the picker must list it.
    // `visited` breaks the include diamonds these shaders are full of (structs/binding/common).
    void ListVariations(String file, std::vector<Variation>& out, std::vector<String>* visited = nullptr)
    {
        ZoneScoped;

        std::vector<String> ownedVisited;
        if (visited == nullptr)
            visited = &ownedVisited;
        for (auto& seen : *visited)
            if (seen == file)
                return;
        visited->push_back(file);

        String line;
        std::ifstream myfile((std::string)Resolve(file));
        if (!myfile.is_open())
            return;

        while (getline(myfile, line))
        {
            if (line.find("#include") != -1)
            {
                size_t index = line.find("\"");
                if (index != -1)
                    ListVariations(String(shadersPath + line.substr(index + 1, line.find_last_of("\"") - 1 - index)), out, visited);
            }
            else
            {
                Variation variation;
                if (ParsePragma(line, variation))
                {
                    variation.file = file;
                    out.push_back(variation);
                }
            }
        }
    }

    bool Parse(Shader& shader, String& file, String& shaderName, DeclaredTargets* declaredTargets = nullptr)
    {
        ZoneScoped;
        DeclaredTargets ownedTargets;
        if (declaredTargets == nullptr)
            declaredTargets = &ownedTargets;

        bool compiled = false;
        String diskFile = Resolve(file); // creationTime is keyed by it: the hot-reload check stats those keys
        struct stat result;
        if (stat(diskFile.c_str(), &result) == 0 && shader.creationTime.find(diskFile) == shader.creationTime.end())
            shader.creationTime[diskFile] = result.st_mtime;

        String line;
        std::ifstream myfile(diskFile);
        if (!myfile.is_open())
            return false;

        while (getline(myfile, line))
        {
            if (line.find("#include") != -1)
            {
                size_t index = line.find("\"");
                if (index != -1)
                {
                    String includeFile = String((shadersPath + line.substr(index + 1, line.find_last_of("\"") - 1 - index)).c_str());
                    compiled |= Parse(shader, includeFile, shaderName, declaredTargets);
                }
                continue;
            }

            ParseDeclaredTarget(line, *declaredTargets);

            Variation variation;
            if (ParsePragma(line, variation) && variation.name == shaderName) // only compile the requested shader
                compiled = BuildVariation(shader, file, *FindStage(variation.stage), variation, *declaredTargets);
        }
        return compiled;
    }

    bool Load(Shader& shader, String file, String shaderName)
    {
        shaderStats.BeginPass(file, shaderName);
        bool compiled = Parse(shader, file, shaderName);
        shaderStats.EndPass(compiled);
        if (compiled)
            IOs::Log("compiled {}", file.c_str());
        return compiled;
    }
};


class AssetLibrary;
extern AssetLibrary assetLibrary;

// The asset library: the catalog, the loaders that bring each asset type in, and the loaded objects
// themselves. Assets are requested with Get<T> and streamed in a few per frame (LoadAssets).
class AssetLibrary : public AssetCatalog
{
public:
    // loaded objects, by Asset::storageIndex
    MeshStorage meshStorage;            // GPU geometry pools + BLAS; Mesh entries by storageIndex
    AssetStore<Resource> textureStore;
    AssetStore<Shader> shaderStore;

    // loaders and importers
    TextureLoader textureLoader{ *this };
    MeshLoader meshLoader{ *this };
    SceneLoader sceneLoader{ *this, meshLoader, textureLoader };
    ShaderLoader shaderLoader;
    OMMBaker ommBaker{ *this, meshLoader };

    std::unordered_map<assetID, uint> loadingRequest;
    int meshLoadingLimit = 5;
    int shaderLoadingLimit = 5;
    int textureLoadingLimit = 5;
    int unloadFrameThreshold = 600;
    int meshLoaded = 0;
    int shaderLoaded = 0;
    int textureLoaded = 0;

    // Nothing queued for next frame and nothing streamed in during this one.
    // LoadAssets() clears loadingRequest as it drains it, so anything still in
    // there was requested by a Get() later in the frame -- i.e. still missing.
    // Callers should require this to hold for several consecutive frames, since
    // one quiet frame does not mean the scene finished streaming.
    bool IsIdle() const
    {
        return loadingRequest.empty() && meshLoaded == 0 && shaderLoaded == 0 && textureLoaded == 0;
    }

    PerFrame<CommandBuffer> commandBuffer;
    const char* name = "AssetLibraryUpload";

    void On()
    {
        ZoneScoped;
        for (uint i = 0; i < FRAMEBUFFERING; i++)
        {
            commandBuffer.Get(i).On(gpu.graphicQueue, name); // not copyQueue: BLAS builds need it. Not compute: the frame-start passes waiting on it are on graphics (see Renderer.h)
        }
        namespace fs = std::filesystem;
        std::error_code ec;
        fs::create_directories((std::string)assetsPath, ec);
#ifndef SEED_DEPLOY // a deployed game ships only Cache, no import sources
        fs::create_directories((std::string)importPath, ec);
#endif

        meshStorage.On();
        meshLoader.On();
        sceneLoader.On();
        textureLoader.On();
        shaderLoader.On();
        ommBaker.On();

        world.afterLoad = [](const World::LoadResult& r) { assetLibrary.RestoreMissingTextures(r); };
    }

    // A loaded scene / prefab can reference textures whose Cache\<id>.tex is gone (fresh or wiped
    // Cache, scene copied from another project). Get<Resource> only probes the cache, so rebuild
    // them here from Source, by the file name the Texture entity carries: TextureLoader ids are
    // hash(name), so Write(name) recreates exactly the id the scene already refers to.
    // Synchronous: a one-time cost per missing texture, then the cache holds it.
    void RestoreMissingTextures(const World::LoadResult& r)
    {
        ZoneScoped;
#ifndef SEED_DEPLOY // a deployed game has no import sources
        for (const EntityBase& eb : r.created)
        {
            World::Entity e = eb;
            if (!e.IsValid() || !e.Has<Components::Texture>() || !e.Has<Components::Name>())
                continue;
            assetID id = e.Get<Components::Texture>().id;
            String name = e.Get<Components::Name>().name;
            if (id == assetID::Invalid || name.empty())
                continue;
            if (map.contains(id) || ProbeCache(id))
                continue;
            if (std::hash<std::string>{}(name) != id.hash)
            {
                IOs::Log("  texture '{}': no cache file and its id is not hash(name), cannot rebuild it from Source", name.c_str());
                continue;
            }
            IOs::Log("  texture '{}': no cache file, importing it from Source", name.c_str());
            if (textureLoader.Write(name) == assetID::Invalid)
                IOs::Log("Fail to import texture {}", name.c_str());
        }
#endif
    }

    void Off()
    {
        ZoneScoped;
        shaderLoader.Off();
        ommBaker.Off();
        textureLoader.Off();
        meshLoader.Off();
        sceneLoader.Off();
        meshStorage.Off();
        textureStore.Clear();
        shaderStore.Clear();
        for (uint i = 0; i < FRAMEBUFFERING; i++)
        {
            commandBuffer.Get(i).Off();
        }

        map.clear();
        assetsAlive.clear();
        loadingRequest.clear();
    }

    void Open() { commandBuffer->Open(name); }
    void Close() { commandBuffer->Close(); }

    void Execute()
    {
        // ordered after the previous frame's last submission (no Wait when it's on the same queue)
        if (endOfLastFrame != nullptr)
            commandBuffer->WaitFor(endOfLastFrame->GetPrevious());
        commandBuffer->Execute(name);
    }

    void CheckAssetsLifeTime()
    {
        ZoneScoped;
        for (uint i = 0; i < assetsAlive.size(); i++)
        {
            assetID ID = assetsAlive[i];
            auto& item = map[ID];
            if (item.type == AssetType::shader)
            {
                if (Get<Shader>(ID)->NeedReload())
                {
                    LoadAsset(ID, false);
                }
            }
            else if (item.type == AssetType::mesh || item.type == AssetType::texture)
            {
                item.lastGetFrameCount++;
                if (item.lastGetFrameCount > (uint)unloadFrameThreshold)
                {
                    if (item.type == AssetType::texture)
                    {
                        textureStore.Release(item.storageIndex);
                        item.storageIndex = ~0u;
                        assetsAlive[i] = assetsAlive.back();
                        assetsAlive.pop_back();
                        i--;
                    }
                    // Mesh eviction deferred: MeshStorage has no slot reclaim yet (only BLAS.Release).
                    // Meshes stay resident until that exists -- see plan risks.
                }
            }
        }
    }

    // The loaded object behind a storage index, in the store of its type.
    template<typename T>
    T* Loaded(uint storageIndex)
    {
        if constexpr (std::is_same_v<T, Mesh>)
        {
            auto it = meshStorage.allMeshes.find(storageIndex);
            return it == meshStorage.allMeshes.end() ? nullptr : &it->second;
        }
        else if constexpr (std::is_same_v<T, Shader>)
            return shaderStore.Find(storageIndex);
        else
        {
            static_assert(std::is_same_v<T, Resource>, "assets are meshes, shaders or textures");
            return textureStore.Find(storageIndex);
        }
    }

    template<typename T>
    T* Get(assetID id, bool immediate = false)
    {
        if (id == assetID::Invalid)
            return nullptr;

        if (!map.contains(id) && !ProbeCache(id))
            return nullptr;

        auto& asset = map[id];
        if (!asset.Resident())
        {
            if (!immediate)
            {
                lock.lock();
                loadingRequest[id]++;
                lock.unlock();
                return nullptr;
            }
            LoadAsset(id, true);
        }

        if (asset.Resident())
        {
            asset.lastGetFrameCount = 0;
            return Loaded<T>(asset.storageIndex);
        }
        return nullptr;
    }

    // Loads a scene from any file: a .seed is a world snapshot (World::Load), anything else
    // (gltf / glb / fbx ...) goes through the importer.
    World::LoadResult LoadScene(String path)
    {
        if (World::IsWorldFile(path))
            return world.Load(path);
        World::LoadResult result;
        result.root = sceneLoader.Load(path);
        result.imported = true;
        return result;
    }

    void LoadAssets()
    {
        //ZoneScoped;
        meshLoaded = 0;
        shaderLoaded = 0;
        textureLoaded = 0;

        for (auto& item : loadingRequest)
        {
            assetID id = item.first;
            
            LoadAsset(id, false);

            if (meshLoaded > meshLoadingLimit && shaderLoaded > shaderLoadingLimit && textureLoaded > textureLoadingLimit)
                break;
        }
        loadingRequest.clear();
        CheckAssetsLifeTime();
    }

    void LoadAsset(assetID id, bool ignoreBudget)
    {
        switch (map[id].type)
        {
        case AssetType::mesh:
            if ((ignoreBudget || meshLoaded < meshLoadingLimit) && LoadMesh(id)) meshLoaded++;
            break;
        case AssetType::shader:
            if ((ignoreBudget || shaderLoaded < shaderLoadingLimit) && LoadShader(id)) shaderLoaded++;
            break;
        case AssetType::texture:
            if ((ignoreBudget || textureLoaded < textureLoadingLimit) && LoadTexture(id)) textureLoaded++;
            break;
        default:
            seedAssert(false);
            break;
        }
    }

private:
    // the asset is now in its store at `storageIndex` (caller holds the lock)
    void MarkResident(assetID id, uint storageIndex)
    {
        Asset& asset = map[id];
        if (!asset.Resident())
            assetsAlive.push_back(id);
        asset.storageIndex = storageIndex;
        asset.lastGetFrameCount = 0;
    }

    bool LoadMesh(assetID id)
    {
        MeshData meshData = meshLoader.Read(map[id].path);
        if (meshData.vertices.size() == 0)
            return false;
        OMMData ommData;
        bool hasOMM = meshLoader.ReadOMM(map[id].path, ommData);
        Mesh& mesh = meshStorage.GetOrCreate(meshData, commandBuffer.Get(), hasOMM ? &ommData : nullptr);
        std::lock_guard<std::shared_mutex> lk(lock);
        MarkResident(id, mesh.storageIndex);
        return true;
    }

    // A shader reloads in place (hot reload): its slot, and every Shader& handed out, stay the same.
    bool LoadShader(assetID id)
    {
        auto tokens = map[id].path.Split("|");
        Shader shader;
        if (!shaderLoader.Load(shader, tokens[0], tokens[1]))
        {
            // Failed compile: keep the last-good shader live, but copy the edited file's timestamps
            // onto it so NeedReload() doesn't recompile every frame (reload storm) until the source
            // actually changes again. Fixing the file bumps mtime -> reloads.
            if (Shader* live = Loaded<Shader>(map[id].storageIndex))
                live->creationTime = shader.creationTime;
            shader.Release();
            return false;
        }
        std::lock_guard<std::shared_mutex> lk(lock);
        uint index = map[id].storageIndex;
        Shader* slot = Loaded<Shader>(index);
        if (slot == nullptr)
            slot = &shaderStore.Claim(index);
        *slot = std::move(shader);
        MarkResident(id, index);
        return true;
    }

    bool LoadTexture(assetID id)
    {
        Resource texture = textureLoader.Read(map[id].path, map[id].originalFilePath);
        if (texture.allocation == nullptr)
            return false;
        std::lock_guard<std::shared_mutex> lk(lock);
        uint index;
        textureStore.Claim(index) = std::move(texture);
        MarkResident(id, index);
        return true;
    }
};
AssetLibrary assetLibrary;
