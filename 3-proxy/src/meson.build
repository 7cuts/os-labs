project(
  'lab-proxy',
  'c',
  default_options: ['c_std=c23',])


add_project_arguments('-fno-omit-frame-pointer', language: 'c')
incdir = include_directories('include')

sources = ['parser/picohttpparser.c',
            'client_handler.c',
            'cache.c',
            'main.c',
            'master.c',
            'log.c',
            'listen.c',
            'peer.c',
            'request_response.c',
            'send.c',
            'target.c',
            'gc.c'
          ]


dep_thread = dependency('threads')

executable('proxy', sources, dependencies: dep_thread, include_directories: incdir)
