# Compilation command:
cc main.c -lpthread -g


# Program should fail un unlocking mutex with error 
# "Operation not permitted". It is the message for EPERM.
# Then open `man pthread_mutex_unlock` and find what that means. 

# Also program demonstrates that doing the same trick with semaphores is ok.  