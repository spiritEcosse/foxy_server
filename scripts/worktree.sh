#!/bin/bash

# Git Worktree Helper Script
# Provides functions to manage git worktrees with new branches

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Print colored output
print_success() {
    local message="$1"
    echo -e "${GREEN}✓ ${message}${NC}"
    return 0
}
print_error() {
    local message="$1"
    echo -e "${RED}✗ ${message}${NC}"
    return 0
}
print_warning() {
    local message="$1"
    echo -e "${YELLOW}⚠ ${message}${NC}"
    return 0
}
print_info() {
    local message="$1"
    echo -e "${BLUE}ℹ ${message}${NC}"
    return 0
}

# Trust the worktree's .envrc, which loads ~/.config/foxy_server/env
allow_direnv() {
    local worktree_path="$1"

    if command -v direnv &>/dev/null; then
        print_info "Running direnv allow in worktree..."
        (cd "$worktree_path" && direnv allow)
        print_success "direnv allow done — env vars will auto-load on cd"
    else
        print_warning "direnv not installed — run 'direnv allow' manually after cd"
    fi
    return 0
}

# Show usage information
show_usage() {
    echo "Git Worktree Helper"
    echo ""
    echo "Usage:"
    echo "  $0 add <branch-name> [worktree-path]             Add worktree with new branch from current branch"
    echo "  $0 remove <worktree-path> [--force]              Remove worktree and optionally delete branch"
    echo "  $0 list                                          List all worktrees"
    echo "  $0 help                                          Show this help"
    echo ""
    echo "Options:"
    echo "  --force     Force removal of worktree even if it has modified/untracked files (for remove)"
    echo ""
    echo "Examples:"
    echo "  $0 add feature-login                    # Creates worktree in ../feature-login"
    echo "  $0 add feature-login /tmp/feature-login # Creates worktree in /tmp/feature-login"
    echo "  $0 remove ../feature-login              # Removes worktree and prompts to delete branch"
    echo "  $0 remove ../feature-login --force      # Force removes worktree and prompts to delete branch"
    echo ""
    return 0
}

# Validate we're in a git repository
check_git_repo() {
    if ! git rev-parse --git-dir > /dev/null 2>&1; then
        print_error "Not in a git repository"
        exit 1
    fi
    return 0
}

# Add worktree with new branch from current branch
add_worktree() {
    local branch_name="$1"
    local worktree_path="$2"

    if [[ -z "$branch_name" ]]; then
        print_error "Branch name is required"
        show_usage
        exit 1
    fi

    # Default worktree path if not provided
    if [[ -z "$worktree_path" ]]; then
        worktree_path="../$branch_name"
    fi

    # Check if branch already exists
    if git show-ref --verify --quiet "refs/heads/$branch_name"; then
        print_error "Branch '$branch_name' already exists"
        print_info "Use 'git branch -D $branch_name' to delete it first, or choose a different name"
        exit 1
    fi

    # Check if worktree path already exists
    if [[ -e "$worktree_path" ]]; then
        print_error "Path '$worktree_path' already exists"
        exit 1
    fi

    local current_branch=$(git branch --show-current)
    print_info "Creating branch '$branch_name' from current branch '$current_branch'"
    print_info "Setting up worktree at '$worktree_path'"

    # Create worktree with new branch
    git worktree add -b "$branch_name" "$worktree_path"

    print_success "Worktree created successfully!"
    print_info "Branch: $branch_name"
    print_info "Path: $(realpath "$worktree_path")"

    allow_direnv "$worktree_path"

    print_info "To switch to the worktree: cd $worktree_path"
    return 0
}

# Remove worktree and optionally delete branch
remove_worktree() {
    local worktree_path="$1"
    local force="$2"

    if [[ -z "$worktree_path" ]]; then
        print_error "Worktree path is required"
        show_usage
        exit 1
    fi

    # Check if worktree exists
    if ! git worktree list | grep -q "$worktree_path"; then
        print_error "Worktree '$worktree_path' not found"
        print_info "Available worktrees:"
        git worktree list
        exit 1
    fi

    # Get the branch name associated with this worktree
    local branch_name=$(git worktree list | grep "$worktree_path" | awk '{print $3}' | tr -d '[]')

    print_info "Removing worktree at '$worktree_path'"
    print_info "Associated branch: '$branch_name'"

    if [[ "$force" == "true" ]]; then
        print_warning "Using --force: Any modified or untracked files will be discarded!"
        git worktree remove --force "$worktree_path"
    else
        git worktree remove "$worktree_path"
    fi

    print_success "Worktree removed successfully"

    # Ask if user wants to delete the branch
    if [[ -n "$branch_name" && "$branch_name" != "(detached" ]]; then
        echo ""
        print_warning "The branch '$branch_name' still exists."
        read -p "Do you want to delete the branch '$branch_name'? (y/N): " -n 1 -r
        echo ""

        if [[ $REPLY =~ ^[Yy]$ ]]; then
            git branch -D "$branch_name"
            print_success "Branch '$branch_name' deleted"
        else
            print_info "Branch '$branch_name' kept"
        fi
    fi
    return 0
}

# List all worktrees
list_worktrees() {
    print_info "Current worktrees:"
    git worktree list
    return 0
}

# Parse arguments for remove command
parse_remove_args() {
    local worktree_path="$1"
    local arg2="$2"
    local force="false"

    if [[ "$arg2" == "--force" ]]; then
        force="true"
    elif [[ -n "$arg2" ]]; then
        print_error "Unknown option: $arg2"
        show_usage
        exit 1
    fi

    remove_worktree "$worktree_path" "$force"
    return 0
}

# Main script logic
main() {
    local cmd="${1:-}"
    local arg2="$2"
    local arg3="$3"

    check_git_repo

    case "${cmd}" in
        "add")
            add_worktree "${arg2}" "${arg3}"
            ;;
        "remove")
            parse_remove_args "${arg2}" "${arg3}"
            ;;
        "list")
            list_worktrees
            ;;
        "help"|"--help"|"-h")
            show_usage
            ;;
        "")
            print_error "No command provided"
            show_usage
            exit 1
            ;;
        *)
            print_error "Unknown command: ${cmd}"
            show_usage
            exit 1
            ;;
    esac
    return 0
}

# Run main function with all arguments
main "$@"
