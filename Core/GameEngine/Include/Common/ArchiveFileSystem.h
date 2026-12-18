/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------
//
//                       Westwood Studios Pacific.
//
//                       Confidential Information
//                Copyright (C) 2001 - All Rights Reserved
//
//----------------------------------------------------------------------------
//
// Project:    Generals
//
// Module:     Archive files
//
// File name:  Common/ArchiveFileSystem.h
//
// Created:    11/26/01 TR
//
//----------------------------------------------------------------------------

#pragma once

#define MUSIC_BIG "Music.big"

//----------------------------------------------------------------------------
//           Includes
//----------------------------------------------------------------------------

#include "Common/SubsystemInterface.h"
#include "Common/AsciiString.h"
#include "Common/FileSystem.h" // for typedefs, etc.
#include "Common/STLTypedefs.h"

//----------------------------------------------------------------------------
//           Forward References
//----------------------------------------------------------------------------

class File;
class ArchiveFile;

//----------------------------------------------------------------------------
//           Type Defines
//----------------------------------------------------------------------------


//===============================
// ArchiveFileSystem
//===============================
/**
  *	Creates and manages ArchiveFile interfaces. ArchiveFiles can be accessed
	* by calling the openArchiveFile() member. ArchiveFiles can be accessed by
	* name or by File interface.
	*
	* openFile() member searches all Archive files for the specified sub file.
	*/
//===============================
class ArchivedDirectoryInfo;
class DetailedArchivedDirectoryInfo;
class ArchivedFileInfo;

typedef std::map<AsciiString, DetailedArchivedDirectoryInfo> DetailedArchivedDirectoryInfoMap; // Archived directory name to detailed archived directory info
typedef std::map<AsciiString, ArchivedDirectoryInfo> ArchivedDirectoryInfoMap; // Archived directory name to archived directory info
typedef std::map<AsciiString, ArchivedFileInfo> ArchivedFileInfoMap; // Archived file name to archived file info
typedef std::map<AsciiString, ArchiveFile *> ArchiveFileMap; // Archive file name to archive data
typedef std::multimap<AsciiString, ArchiveFile *> ArchivedFileLocationMap; // Archived file name to archive data

class ArchivedDirectoryInfo
{
public:
	AsciiString								m_path; // The full path to this directory
	AsciiString								m_directoryName; // The current directory
	ArchivedDirectoryInfoMap	m_directories; // Contained leaf directories
	ArchivedFileLocationMap		m_files; // Contained files
};

class DetailedArchivedDirectoryInfo
{
public:
	AsciiString												m_directoryName;
	DetailedArchivedDirectoryInfoMap	m_directories;
	ArchivedFileInfoMap								m_files;
};

class ArchivedFileInfo
{
public:
	AsciiString m_filename;
	AsciiString m_archiveFilename;
	UnsignedInt m_offset;
	UnsignedInt m_size;

	ArchivedFileInfo()
		: m_offset(0)
		, m_size(0)
	{
	}
};


class ArchiveFileSystem : public SubsystemInterface
{
public:
	ArchiveFileSystem();
	virtual ~ArchiveFileSystem() override;

	virtual void postProcessLoad() override = 0;

	// ArchiveFile operations
	virtual ArchiveFile*	openArchiveFile( const Char *filename ) = 0;		///< Create new or return existing Archive file from file name
	virtual void					closeArchiveFile( const Char *filename ) = 0;		///< Close the one specified big file.
	virtual void					closeAllArchiveFiles() = 0;								///< Close all Archive files currently open

	// File operations
	virtual File*					openFile( const Char *filename, Int access = 0, FileInstance instance = 0);	///< Search Archive files for specified file name and open it if found
	virtual void					closeAllFiles() = 0;									///< Close all files associated with Archive files
	virtual Bool					doesFileExist(const Char *filename, FileInstance instance = 0) const;	///< return true if that file exists in an archive file somewhere.

	void					getFileListInDirectory(const AsciiString& currentDirectory, const AsciiString& originalDirectory, const AsciiString& searchName, FilenameList &filenameList, Bool searchSubdirectories) const; ///< search the given directory for files matching the searchName (egs. *.ini, *.rep).  Possibly search subdirectories.  Scans each Archive file.
	Bool					getFileInfo(const AsciiString& filename, FileInfo *fileInfo, FileInstance instance = 0) const; ///< see FileSystem.h

	virtual Bool	loadBigFilesFromDirectory(AsciiString dir, AsciiString fileMask, Bool overwrite = FALSE) = 0;

	// Unprotected this for copy-protection routines
	ArchiveFile* getArchiveFile(const AsciiString& filename, FileInstance instance = 0) const;

	void loadMods();
	void loadManagedMods(); ///< GeneralsX: the mods switched on in the Android launcher's Mods screen (GXManagedMods.h)

	/// GeneralsX @feature Flux Build 05/11/2026 Adds the BIG archives in dir that are named without
	/// ".big" -- no extension ("!HotkeysLeikezeZH") or ".zh" -- to list, under their own names. Only
	/// files that start with the BIGF signature (the only one the loader opens) are added.
	static void addRenamedBigArchives(const AsciiString& dir, FilenameList& list, Bool searchSubdirectories);

	ArchivedDirectoryInfo* friend_getArchivedDirectoryInfo(const Char* directory);

#if defined(GENONLINE)
	/// GeneralsX @feature Flux Build 05/12/2026 GO port: GeneralsOnline's sign-in reports the names of the BIG
	/// archives the game mounted (AuthSessionRequest.data_archives). GO's ArchiveFileSystem keeps that list while
	/// it mounts the game folders; Flux keeps its own mounting and reports every mounted archive, mods included.
	std::vector<AsciiString> getGameFolderArchives() const
	{
		std::vector<AsciiString> paths;
		for (ArchiveFileMap::const_iterator it = m_archiveFileMap.begin(); it != m_archiveFileMap.end(); ++it)
			paths.push_back(it->first);
		return paths;
	}
	/// TRUE when the archive providing this file is a GO UI data pack (genonline_*.big)
	Bool isGenOnlineMenuFile(const AsciiString& filename) const;
	/// Where an archived file lies on disk: the archive file that holds it, and its place in that file.
	Bool findFileOnDisk(const AsciiString& filename, AsciiString* diskPath, UnsignedInt* offset, UnsignedInt* size) const;
	/// Replaces the archive of the loaded map and takes ownership of the new one. nullptr only unmounts.
	void mountMapArchive(ArchiveFile* archive);
	/// Creates an empty ArchiveFile backed by the active filesystem implementation.
	virtual ArchiveFile* newArchiveFile(const AsciiString& name, const AsciiString& path) { (void)name; (void)path; return nullptr; }
#endif

protected:
	struct ArchivedDirectoryInfoResult
	{
		ArchivedDirectoryInfoResult() : dirInfo(nullptr) {}
		Bool valid() const { return dirInfo != nullptr; }

		ArchivedDirectoryInfo* dirInfo;
		AsciiString lastToken; ///< Synonymous for file name if the search directory was a file path
	};

	ArchivedDirectoryInfoResult getArchivedDirectoryInfo(const Char* directory);

	virtual void loadIntoDirectoryTree(ArchiveFile *archiveFile, Bool overwrite = FALSE, Bool sortedByName = FALSE);	///< load the archive file's header information and apply it to the global archive directory tree. sortedByName inserts by archive filename order (the addon-number convention), ignoring overwrite.

#if defined(GENONLINE)
	void removeUnmountedFiles(ArchivedDirectoryInfo& dirInfo, const std::vector<ArchiveFile*>& unmounted);
	ArchiveFile* m_mapArchive = nullptr;	///< the archive of the loaded map
	ArchiveFile* m_retiredMapArchive = nullptr;	///< the map archive before it, kept for one more map because a stream may still read it
	mutable FastCriticalSectionClass m_directoryMutex;	///< the texture load thread looks files up while a map archive is mounted
#endif
	ArchiveFileMap m_archiveFileMap;
	ArchivedDirectoryInfo m_rootDirectory;
	std::vector<AsciiString> m_managedModArchives; ///< mounted by loadManagedMods, lowest priority first
};


extern ArchiveFileSystem *TheArchiveFileSystem;

// GeneralsX @feature Flux Build 05/12/2026 GO port (owner: mods play Skirmish and LAN, never online): the mod that keeps
// this game out of GO's online play, empty when none. Set by ArchiveFileSystem::loadMods (Zero Hour): a mod with game
// data (the community patch rule) or a mod archive carrying online screens (Window/Menus/WOL*.wnd), which GO's menus
// cannot drive.
const AsciiString& gxOnlineBlockingMod();

//----------------------------------------------------------------------------
//           Inlining
//----------------------------------------------------------------------------
