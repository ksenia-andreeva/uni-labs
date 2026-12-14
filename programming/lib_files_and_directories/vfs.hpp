#pragma once
#include <memory>
#include <string>
#include <vector> 

namespace vfs {

class Entry { 
public:
    virtual ~Entry() = default;

    const std::string& name() const noexcept;

    virtual std::size_t size() const noexcept = 0;
    virtual std::unique_ptr<Entry> clone() const = 0;

protected:
    explicit Entry(std::string name);
    Entry(const Entry&) = default;
    Entry& operator=(const Entry&) = delete;

private:
    std::string name_; 
};

class File final : public Entry {
public:
    explicit File(std::string name, std::string content = {});
    File(const File&) = default;

    const std::string& content() const noexcept;
    void write(std::string content);

    std::size_t size() const noexcept override;
    std::unique_ptr<Entry> clone() const override;

private:
    std::string content_;
};

class Directory final : public Entry {
public:
    explicit Directory(std::string name);
    Directory(const Directory& other);

    void add(std::unique_ptr<Entry> entry);
    Entry* find(const std::string& name) noexcept;
    const Entry* find(const std::string& name) const noexcept;
    bool remove(const std::string& name) noexcept;
    std::size_t count() const noexcept;
    std::size_t size() const noexcept override;
    std::unique_ptr<Entry> clone() const override;

private:
    std::vector<std::unique_ptr<Entry>> children_;
};

} // namespace vfs 