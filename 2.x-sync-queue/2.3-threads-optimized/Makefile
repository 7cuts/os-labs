TARGET   = thread-example
SRCS     = thread.c storage.c
HDRS     = storage.h

CC       = gcc
RM       = rm
CFLAGS   = -g -Wall -Wextra -O0 -pthread
LIBS     = -lpthread
INCLUDE_DIR = .
BUILD_DIR   = build

# по одному варианту синхронизации на бинарь
SYNCS = MUTEX SPINLOCK RWLOCK RWLOCK_PREFER_WRITER
BINS  = $(foreach s,$(SYNCS),$(BUILD_DIR)/$(TARGET)-$(shell echo $(s) | tr A-Z a-z))

.PHONY: all clean tsan

all: $(BINS)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# $* не подойдёт для имени с суффиксом, поэтому определяем вариант явно через правила ниже
define SYNC_RULE
$(BUILD_DIR)/$(TARGET)-$(shell echo $(1) | tr A-Z a-z): $(SRCS) $(HDRS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -DNODE_SYNC_$(1) -I$(INCLUDE_DIR) $(SRCS) $(LIBS) -o $$@
endef
$(foreach s,$(SYNCS),$(eval $(call SYNC_RULE,$(s))))

clean:
	$(RM) -rf $(BUILD_DIR) *.o $(TARGET)
