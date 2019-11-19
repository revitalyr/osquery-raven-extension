#include "stdafx.h"

#include <memory>
#include <algorithm>
#include <functional>
#include <unordered_map>
#include <string>

#include <boost/locale.hpp>
#include <boost/algorithm/string.hpp>

#include <tsk/libtsk.h>
#include <tsk/fs/tsk_ntfs.h>

#include "helpers.h"
#include "FindFileFromOffset.h"
#include "guards.h"

class FindFileFromOffsetTSK : public IFindFileFromOffset {
	TSK_IMG_INFO* _img_info;
	TSK_FS_INFO* _fs_info;

	UpdateFunc _updateFunc;
	CancelFunc _cancelFunc;

	friend TSK_WALK_RET_ENUM dirAct(TSK_FS_FILE *f, const char *path, void *ptr);
	TSK_WALK_RET_ENUM dirAct(TSK_FS_FILE *f, const char *path);

	friend TSK_WALK_RET_ENUM searchAct(TSK_FS_FILE *f, const char *path, void *ptr);
	TSK_WALK_RET_ENUM searchAct(TSK_FS_FILE *f, const char *path);

	friend TSK_WALK_RET_ENUM searchActRes(TSK_FS_FILE *f, const char *path, void *ptr);
	TSK_WALK_RET_ENUM searchActRes(TSK_FS_FILE *f, const char *path);

	TSK_INUM_T _mft_addr;
	TSK_INUM_T _processed;
	std::unordered_map<TSK_INUM_T /*dwMFTRecNumber*/, std::list<INT64> /*offsets*/> _resident_match;

	inline std::string to_tsk_path(FilePath const& path)
	{
		std::string p = boost::locale::conv::utf_to_utf<char>(path.wstring());
		std::replace(p.begin(), p.end(), '\\', '/');
		return p;
	}

	friend class FileReader;
	friend std::string GetTSKFsType(IFindFileFromOffsetPtr tsk);

public:
	FindFileFromOffsetTSK(std::string const& drive);
	~FindFileFromOffsetTSK();

	bool FileAttributesToString(FilePath const& file, std::string& attributes);

	void Search(UpdateFunc updateFunc, CancelFunc cancelFunc);

	operator bool();
};

IFindFileFromOffsetPtr AllocFileFromOffsetTSK(std::string const& drive)
{
	return IFindFileFromOffsetPtr((IFindFileFromOffset*) new FindFileFromOffsetTSK(drive));
}

FindFileFromOffsetTSK::FindFileFromOffsetTSK(std::string const& drive)
	: _img_info(NULL)
	, _fs_info(NULL)
	, _mft_addr(0)
	, _processed(0)
{
	_img_info = tsk_img_open_utf8_sing(drive.c_str(), TSK_IMG_TYPE_DETECT, 0);
	if (_img_info) {
		_fs_info = tsk_fs_open_img(_img_info, 0, TSK_FS_TYPE_DETECT);
	}
}

FindFileFromOffsetTSK::operator bool()
{
	return _img_info && _fs_info;
}

FindFileFromOffsetTSK::~FindFileFromOffsetTSK()
{
	if (_fs_info) {
		tsk_fs_close(_fs_info);
		_fs_info = NULL;
	}
	if (_img_info) {
		tsk_img_close(_img_info);
		_img_info = NULL;
	}
}

TSK_WALK_RET_ENUM
FindFileFromOffsetTSK::searchActRes(TSK_FS_FILE *f, const char *path)
{
	if (_cancelFunc()) {
		return TSK_WALK_STOP;
	}

	TSK_FS_META *meta = f->meta;
	if (!meta || TSK_FS_IS_DIR_META(meta->type)) {
		return TSK_WALK_CONT;
	}

	TskFsAttribute attr(tsk_fs_file_attr_get(f));

	std::unique_ptr<char> block_buf;

	if (attr.getFlags() & TSK_FS_ATTR_NONRES
		&& f->name->name_size >= 5
		&& f->name->name[0] == '$'
		&& f->name->name[1] == 'M'
		&& f->name->name[2] == 'F'
		&& f->name->name[3] == 'T'
		&& f->name->name[4] == '\0')
	{
		_mft_addr = meta->addr;

		int runCount = attr.getRunCount();
		for (int j = 0; j < runCount; ++j)
		{
			const TskFsAttrRun* run(attr.getRun(j));
			TSK_DADDR_T addr = run->getAddr();
			TSK_DADDR_T len = run->length();
			auto res = _matchFunc(addr * _fs_info->block_size, len * _fs_info->block_size);
			if (res.size()) {
				//
				// only for NTFS and resident files
				// all matched files will point to $MFT
				//
				if (!block_buf) {
					block_buf.reset(new char[_fs_info->block_size]);
				}
				TSK_DADDR_T block_addr_readed = 0;
				for (auto& r : res) {
					TSK_DADDR_T block_addr = r / _fs_info->block_size;
					if (block_addr != block_addr_readed) {
						if (tsk_fs_read_block(_fs_info, block_addr, block_buf.get(), _fs_info->block_size) != _fs_info->block_size)
							break;
						block_addr_readed = block_addr;
					}
					for (char *p = block_buf.get() + ((r % _fs_info->block_size) & ~511);
						p >= block_buf.get(); p -= 512)
					{
						if (memcmp(p, "FILE", 4) == 0) {
							ntfs_mft *mft = (ntfs_mft*)p;
							if (*(WORD*) mft->flags)
								_resident_match[*(DWORD*)mft->entry].push_back(r);
							break;
						}
					}
				}
			}
		}
		return TSK_WALK_STOP;
	}

	return TSK_WALK_CONT;
}

TSK_WALK_RET_ENUM searchActRes(TSK_FS_FILE *f, const char *path, void *ptr)
{
	FindFileFromOffsetTSK* pthis = (FindFileFromOffsetTSK*)ptr;
	return pthis->searchActRes(f, path);
}

TSK_WALK_RET_ENUM
FindFileFromOffsetTSK::searchAct(TSK_FS_FILE *f, const char *path)
{
	if (_cancelFunc()) {
		return TSK_WALK_STOP;
	}

	TSK_FS_META *meta = f->meta;
	if (!meta || TSK_FS_IS_DIR_META(meta->type)) {
		return TSK_WALK_CONT;
	}

	_updateFunc((ULONG)_processed++, (ULONG)_fs_info->inum_count);

	TskFsAttribute attr(tsk_fs_file_attr_get(f));

	std::u16string wpath;
	auto getName([this, &path, &f, &wpath]() -> std::u16string& {
		if (wpath.empty()) {
			wpath = boost::locale::conv::utf_to_utf<char16_t>(
				string_utils::utf8_to_loc(path) + string_utils::utf8_to_loc(f->name->name));
		}
		return wpath;
	});

	if (attr.getFlags() & TSK_FS_ATTR_RES) {
		auto it = _resident_match.find((DWORD) meta->addr);
		if (it != _resident_match.end()) {
			for (auto const& i : it->second) {
				_setPathFunc(i, getName());
			}
		}
	} else if (attr.getFlags() & TSK_FS_ATTR_NONRES) {

		if (f->meta->addr == _mft_addr
			&& TSK_FS_TYPE_ISNTFS(_fs_info->ftype))
		{
			// skip $MFT (already processed)
			return TSK_WALK_CONT;
		}

		int runCount = attr.getRunCount();
		for (int j = 0; j < runCount; ++j) {
			const TskFsAttrRun* run(attr.getRun(j));
			TSK_DADDR_T addr = run->getAddr();
			TSK_DADDR_T len = run->length();
			auto res = _matchFunc(addr * _fs_info->block_size, len * _fs_info->block_size);
			if (res.size()) {
				for (auto& r : res) {
					_setPathFunc(r, getName());
				}
			}
		}
	}

	return TSK_WALK_CONT;
}

TSK_WALK_RET_ENUM searchAct(TSK_FS_FILE *f, const char *path, void *ptr)
{
	FindFileFromOffsetTSK* pthis = (FindFileFromOffsetTSK*)ptr;
	return pthis->searchAct(f, path);
}

void FindFileFromOffsetTSK::Search(UpdateFunc updateFunc, CancelFunc cancelFunc)
{
	_updateFunc = updateFunc;
	_cancelFunc = cancelFunc;

	_processed = 0;

	if (TSK_FS_TYPE_ISNTFS(_fs_info->ftype)) {
		_resident_match.clear();
		tsk_fs_dir_walk(_fs_info, _fs_info->root_inum,
			(TSK_FS_DIR_WALK_FLAG_ENUM)TSK_FS_DIR_WALK_FLAG_ALLOC, &::searchActRes, this);
	}

	if (tsk_fs_dir_walk(_fs_info, _fs_info->root_inum,
		(TSK_FS_DIR_WALK_FLAG_ENUM)(TSK_FS_DIR_WALK_FLAG_RECURSE | TSK_FS_DIR_WALK_FLAG_ALLOC), &::searchAct, this))
	{
		return;
	}

	if (TSK_FS_TYPE_ISNTFS(_fs_info->ftype)) {
		_resident_match.clear();
	}
}

std::string GetTSKFsType(IFindFileFromOffsetPtr tsk)
{
	if (tsk) {
		try {
			FindFileFromOffsetTSK* p(dynamic_cast<FindFileFromOffsetTSK*>(tsk.get()));
			if (p) {
				return tsk_fs_type_toname(p->_fs_info->ftype);
			}
		}
		catch (std::exception const&) {
			return "";
		}
	}
	return "";
}
