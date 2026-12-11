project(
  'lab-proxy',
  'c',
  default_options: ['c_std=c23',])


add_project_arguments('-fno-omit-frame-pointer', language: 'c')
incdir = include_directories('src/include')

sources = ['src/client_handler.c',
            'src/cache/cache.c',
            'src/cache/gc.c',
            'src/cli/main.c',
            'src/cli/log.c',
            'src/utils/peer.c',
            'src/utils/picohttpparser.c',
            'src/utils/request_response.c',
            'src/utils/send.c',
            'src/utils/target.c',
            'src/master.c',
            'src/listen.c',
          ]


dep_thread = dependency('threads')

executable('proxy', sources, dependencies: dep_thread, include_directories: incdir)
