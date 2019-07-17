#pragma once

#include <functional>

template <typename ResourceType, ResourceType BAD_RESOURCE = ResourceType()>
class DestroyGuard {
	DestroyGuard(DestroyGuard const & rhs) = delete;
	DestroyGuard & operator = (ResourceType resource) = delete;
	using			Deleter = std::function<void (ResourceType & resource)>;
	ResourceType	_resource;
	Deleter			_deleter;
public:
	
	DestroyGuard()
		: _resource(BAD_RESOURCE)
	{}

	DestroyGuard(ResourceType resource, Deleter deleter)
		: _resource(resource)
		, _deleter(deleter)
	{}
	
	~DestroyGuard() {
		reset();
	}
	
	operator bool() {
		return (BAD_RESOURCE != _resource);
	}
	
	operator ResourceType() const {
		return _resource;
	}
	
	ResourceType data() const {
		return _resource;
	}
	
	void reset(ResourceType resource = BAD_RESOURCE, Deleter deleter = Deleter()) {
		if (_deleter && *this)
			_deleter(_resource);
		
		_resource = resource;
		_deleter = deleter;
	}
	
	bool operator <(DestroyGuard const & rhs) const {
		return _resource < rhs._resource;
	}
};


#ifdef _WIN32

#include <windows.h>

class handle_guard {
	HANDLE _handle;
	bool   _owner;
public:
	handle_guard(HANDLE handle_,
				 bool   owner_ = true)
		: _handle(handle_)
		, _owner(owner_)
	{}

	handle_guard()
		: _handle(NULL)
		, _owner(false)
	{}

	~handle_guard() {
		reset();
	}

	operator bool() {
		return ((INVALID_HANDLE_VALUE != _handle) && _handle);
	}

	operator HANDLE() const {
		return _handle;
	}

	handle_guard & operator = (handle_guard& other_) {
		if (other_ != _handle) {
			reset();
			_handle = other_._handle;
			_owner = other_._owner;
			if (other_._owner)
				other_._owner = false;
		}
		return *this;
	}

	handle_guard & operator = (HANDLE other_) {
		if (other_ != _handle)
			reset(other_);
		return *this;
	}

	void reset(HANDLE other_ = INVALID_HANDLE_VALUE, bool owner_ = true) {
		if (_owner && *this)
			CloseHandle(_handle);
		_handle = other_;
		_owner = owner_;
	}

	bool operator <(handle_guard const & rhs) const {
		return _handle < rhs._handle;
	}
};

class hkey_guard {
	HKEY _handle;
public:
	hkey_guard()
		:_handle(NULL)
	{}

	hkey_guard(HKEY handle_)
		:_handle(handle_)
	{}

	~hkey_guard() {
		if (*this) {
			RegCloseKey(_handle);
		}
	}

	operator bool() {
		return (NULL != _handle);
	}

	hkey_guard & operator = (HKEY handle_) {
		if (_handle)
			RegCloseKey(_handle);
		_handle = handle_;
		return *this;
	}

	operator HKEY() {
		return _handle;
	}
};

class find_file_guard {
    HANDLE _handle;
public:
    find_file_guard(HANDLE handle_)
		:_handle(handle_)
	{}
	
    ~find_file_guard() {
        if (*this) {
            FindClose(_handle);
        }
    }
	
    operator bool() {
        return (INVALID_HANDLE_VALUE != _handle && _handle);
    }
	
    operator HANDLE() {
        return _handle;
    }
};
#endif

class destroy_guard {
public:
	destroy_guard() {}

    destroy_guard(std::function<void()> f)
        : _f(f) {
    }

    virtual ~destroy_guard() {
        if (_f) {
            _f();
        }
    }

    destroy_guard(destroy_guard &&that) {
        std::swap(_f, that._f);
        that._f = nullptr;
    }

    destroy_guard& operator =(destroy_guard &&that) {
        if (this != &that) {
            std::swap(_f, that._f);
        }
        return *this;
    }

    void reset() {
        _f = nullptr;
    }

private:
    destroy_guard(destroy_guard const&) =delete;
    destroy_guard& operator=(destroy_guard const&) = delete;

    std::function<void()> _f;
};
