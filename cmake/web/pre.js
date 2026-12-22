// Mounts the browser's storage at the location of save directories and waits
// until its contents are loaded.
Module['preRun'] = [].concat(Module['preRun'] || [], function() {
	var directory = '/home/web_user/.local/share';
	FS.mkdirTree(directory);
	FS.mount(IDBFS, { autoPersist: true }, directory);
	addRunDependency('fervor-save');
	FS.syncfs(true, function(error) {
		if (error)
			console.warn('Could not load the save directory', error);
		removeRunDependency('fervor-save');
	});
});
