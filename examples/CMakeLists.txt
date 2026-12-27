function(pocketbase_add_example name source)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE pocketbase)
endfunction()

pocketbase_add_example(example_auth_crud auth_crud.cpp)
pocketbase_add_example(example_file_upload file_upload.cpp)
pocketbase_add_example(example_realtime realtime.cpp)
pocketbase_add_example(example_superuser superuser.cpp)
