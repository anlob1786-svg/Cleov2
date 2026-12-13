SDK := $(shell xcrun --sdk iphoneos --show-sdk-path)
cleoloader.dylib: cleo_loader.c fishhook.c fishhook.h
	clang -arch arm64 -isysroot $(SDK) -miphoneos-version-min=12.0 -O2 \
	  -dynamiclib -fvisibility=hidden -o $@ cleo_loader.c fishhook.c \
	  -install_name @executable_path/cleoloader.dylib
	codesign -f -s - $@
clean:
	rm -f cleoloader.dylib
