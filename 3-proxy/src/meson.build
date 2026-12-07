project(
  'lab-proxy', 
  'c', 
  default_options: ['c_std=c23',])

sources = ['parser/picohttpparser.c', 
            'main.c', 
            'log.c', 
            'listen.c', 
            'client_handler.c',
            'request_response.c',
            'send.c',
            'target.c',
            'hash_table/ht.c',
            'hash_table/ht_iter.c']


dep_thread = dependency('threads')

executable('proxy', sources, dependencies: dep_thread)