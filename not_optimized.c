/*
 * Not optimized linked list of 100,000,000 persons.
 *
 * Compile with: gcc -O3 -o not_optimized not_optimized.c
*/

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char *name;
    void *next;
} Person;

char *format_name(const char *name, int index) {
    char buffer[20];
    sprintf(buffer, "person %d", index);
    char *formatted_name = malloc(strlen(buffer) + 1);
    strcpy(formatted_name, buffer);
    return formatted_name;
}

# define MAX_PEOPLE 100000000
int main(int argc, char *argv[]) {
    Person *firstPerson = NULL;
    Person *previousPerson = NULL;

    for (int i = 1; i <= MAX_PEOPLE; i++) {
        Person *person = malloc(sizeof(Person));
        
        person->name = format_name("person", i);
        // printf("Formatted name: %s\n", person->name);

        person->next = NULL;

        if (previousPerson == NULL) {
            firstPerson = person;
        } else {
            previousPerson->next = person;
        }

        previousPerson = person;
    }

    // Person *person = firstPerson;

    // while (person) {
    //     printf("Person name: %s\n", person->name);
    //     person = person->next;
    // }
 
    return 0;
}