project(
  'lab-proxy',
  'c',
  default_options: ['c_std=c23',])


add_project_arguments('-fno-omit-frame-pointer', language: 'c')
incdir = include_directories('src/include')

sources = ['src/client_handler.c',
            'src/shutdown_watcher.c',
            'src/listener.c',

            'src/cache/cache.c',
            'src/cache/download.c',
            'src/cache/entry.c',
            'src/cache/gc.c',
            'src/cache/lock.c',
            'src/cache/lru.c',

            'src/cli/main.c',
            'src/cli/log.c',

            'src/utils/peer2str.c',
            'src/utils/picohttpparser.c',
            'src/utils/parse_request.c',
            'src/utils/parse_response.c',
            'src/utils/parse_target.c',
            'src/utils/send_all.c',
            'src/utils/send_error.c',
          ]


dep_thread = dependency('threads')

executable('proxy', sources, dependencies: dep_thread, include_directories: incdir)
